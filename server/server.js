const express = require("express");
const { execFile } = require("child_process");
const crypto = require("crypto");
const fs = require("fs");
const os = require("os");
const path = require("path");

const app = express();
const PORT = Number(process.env.PORT) || 3001;
const ROOT_DIR = path.resolve(__dirname, "..");
const PUBLIC_DIR = path.join(ROOT_DIR, "public");
const SANDBOX_ROOT = path.join(os.tmpdir(), "vcs-cpp-sandboxes");

const DEFAULT_VCS_BIN =
  process.platform === "win32"
    ? path.join(ROOT_DIR, "vcs.exe")
    : path.join(ROOT_DIR, "vcs");
const VCS_BIN = process.env.VCS_BIN ? path.resolve(process.env.VCS_BIN) : DEFAULT_VCS_BIN;

const ALLOWED_COMMANDS = new Set([
  "init",
  "add",
  "status",
  "commit",
  "log",
  "rollback",
  "checkout",
  "show",
  "help",
]);

const MAX_FILE_BYTES = 512 * 1024;
const SANDBOX_TTL_MS = 2 * 60 * 60 * 1000;

fs.mkdirSync(SANDBOX_ROOT, { recursive: true });

app.use(express.json({ limit: "1mb" }));
app.use(express.static(PUBLIC_DIR));

function getSessionId(req) {
  const raw = (req.query.sessionId || req.body?.sessionId || "").toString().trim();
  if (/^[a-zA-Z0-9_-]{8,64}$/.test(raw)) {
    return raw;
  }
  return crypto.randomBytes(12).toString("hex");
}

function seedSandbox(sandboxDir) {
  fs.mkdirSync(sandboxDir, { recursive: true });
  fs.mkdirSync(path.join(sandboxDir, "src"), { recursive: true });
  fs.writeFileSync(
    path.join(sandboxDir, "README.md"),
    "# Demo Workspace\nEdit files or run `vcs init`, `vcs add .`, and `vcs commit -m \"Initial commit\"`.\n",
    "utf8"
  );
  fs.writeFileSync(
    path.join(sandboxDir, "src", "hello.cpp"),
    "#include <iostream>\nint main() {\n    std::cout << \"Hello from VCS sandbox!\\n\";\n    return 0;\n}\n",
    "utf8"
  );
  fs.writeFileSync(
    path.join(sandboxDir, "notes.txt"),
    "Version 1 notes: deterministic snapshot storage via C++ CommitList.\n",
    "utf8"
  );
}

function ensureSandbox(sessionId) {
  const sandboxDir = path.join(SANDBOX_ROOT, sessionId);
  if (!fs.existsSync(sandboxDir)) {
    seedSandbox(sandboxDir);
  }
  return sandboxDir;
}

function cleanupExpiredSandboxes() {
  try {
    const now = Date.now();
    for (const entry of fs.readdirSync(SANDBOX_ROOT, { withFileTypes: true })) {
      if (!entry.isDirectory()) continue;
      const full = path.join(SANDBOX_ROOT, entry.name);
      const stats = fs.statSync(full);
      if (now - stats.mtimeMs > SANDBOX_TTL_MS) {
        fs.rmSync(full, { recursive: true, force: true });
      }
    }
  } catch {
    // Ignore cleanup errors
  }
}

setInterval(cleanupExpiredSandboxes, 30 * 60 * 1000).unref();

function safeResolve(sandboxDir, relPath) {
  const cleaned = (relPath || "").replace(/\\/g, "/").replace(/^\/+/, "");
  if (!cleaned || cleaned.includes("..") || cleaned === ".vcs" || cleaned.startsWith(".vcs/")) {
    return null;
  }
  const resolved = path.resolve(sandboxDir, cleaned);
  if (!resolved.startsWith(path.resolve(sandboxDir) + path.sep)) {
    return null;
  }
  return { rel: cleaned, abs: resolved };
}

function listFilesRecursive(dirPath, prefix = "") {
  const results = [];
  if (!fs.existsSync(dirPath)) return results;

  for (const entry of fs.readdirSync(dirPath, { withFileTypes: true })) {
    if (prefix === "" && entry.name === ".vcs") continue;
    const rel = prefix ? `${prefix}/${entry.name}` : entry.name;
    const full = path.join(dirPath, entry.name);
    if (entry.isDirectory()) {
      results.push(...listFilesRecursive(full, rel));
    } else if (entry.isFile()) {
      const st = fs.statSync(full);
      results.push({ path: rel, size: st.size });
    }
  }
  return results.sort((a, b) => a.path.localeCompare(b.path));
}

function readRepoState(sandboxDir) {
  const vcsDir = path.join(sandboxDir, ".vcs");
  const initialized = fs.existsSync(vcsDir);
  const files = listFilesRecursive(sandboxDir);

  let head = "";
  const commits = [];
  let staged = [];

  if (initialized) {
    const indexFile = path.join(vcsDir, "index.txt");
    if (fs.existsSync(indexFile)) {
      staged = fs
        .readFileSync(indexFile, "utf8")
        .split(/\r?\n/)
        .map((line) => line.trim())
        .filter(Boolean);
    }

    const metaFile = path.join(vcsDir, "commits.meta");
    if (fs.existsSync(metaFile)) {
      const lines = fs.readFileSync(metaFile, "utf8").split(/\r?\n/);
      for (const line of lines) {
        if (!line.trim()) continue;
        if (line.startsWith("HEAD\t")) {
          head = line.slice(5).trim();
          continue;
        }
        const parts = line.split("\t");
        if (parts.length >= 5) {
          commits.push({
            hash: parts[0],
            timestamp: parts[1],
            fileCount: Number(parts[2]) || 0,
            totalBytes: Number(parts[3]) || 0,
            message: parts.slice(4).join("\t"),
          });
        }
      }
    }
  }

  return { initialized, head, commits, staged, files };
}

function tokenizeCommand(rawInput) {
  const tokens = [];
  let current = "";
  let quote = null;

  for (let i = 0; i < rawInput.length; i += 1) {
    const ch = rawInput[i];
    if (quote) {
      if (ch === quote) {
        quote = null;
      } else {
        current += ch;
      }
    } else if (ch === '"' || ch === "'") {
      quote = ch;
    } else if (/\s/.test(ch)) {
      if (current.length > 0) {
        tokens.push(current);
        current = "";
      }
    } else {
      current += ch;
    }
  }
  if (quote) {
    throw new Error("Unclosed quote in command.");
  }
  if (current.length > 0) {
    tokens.push(current);
  }
  return tokens;
}

function runVcsBinary(sandboxDir, args) {
  return new Promise((resolve) => {
    const start = process.hrtime.bigint();
    execFile(
      VCS_BIN,
      args,
      { cwd: sandboxDir, timeout: 10000, maxBuffer: 1024 * 1024 },
      (error, stdout, stderr) => {
        const durationMs = Number(process.hrtime.bigint() - start) / 1e6;
        resolve({
          exitCode: error && typeof error.code === "number" ? error.code : error ? 1 : 0,
          stdout: stdout || "",
          stderr: stderr || (error && !stderr ? error.message : ""),
          durationMs: Number(durationMs.toFixed(2)),
        });
      }
    );
  });
}

app.get("/api/health", (req, res) => {
  res.json({
    ok: fs.existsSync(VCS_BIN),
    binary: path.basename(VCS_BIN),
  });
});

app.get("/api/state", (req, res) => {
  const sessionId = getSessionId(req);
  const sandboxDir = ensureSandbox(sessionId);
  res.json({ sessionId, state: readRepoState(sandboxDir) });
});

app.get("/api/file", (req, res) => {
  const sessionId = getSessionId(req);
  const sandboxDir = ensureSandbox(sessionId);
  const target = safeResolve(sandboxDir, req.query.path);
  if (!target || !fs.existsSync(target.abs)) {
    return res.status(404).json({ error: "File not found." });
  }
  const content = fs.readFileSync(target.abs, "utf8");
  return res.json({ path: target.rel, content });
});

app.post("/api/file", (req, res) => {
  const sessionId = getSessionId(req);
  const sandboxDir = ensureSandbox(sessionId);
  const target = safeResolve(sandboxDir, req.body?.path);
  if (!target) {
    return res.status(400).json({ error: "Invalid file path." });
  }
  const content = typeof req.body?.content === "string" ? req.body.content : "";
  if (Buffer.byteLength(content, "utf8") > MAX_FILE_BYTES) {
    return res.status(413).json({ error: "File size exceeds 512 KB sandbox limit." });
  }

  fs.mkdirSync(path.dirname(target.abs), { recursive: true });
  fs.writeFileSync(target.abs, content, "utf8");
  return res.json({ ok: true, path: target.rel, state: readRepoState(sandboxDir) });
});

app.delete("/api/file", (req, res) => {
  const sessionId = getSessionId(req);
  const sandboxDir = ensureSandbox(sessionId);
  const target = safeResolve(sandboxDir, req.query.path || req.body?.path);
  if (!target || !fs.existsSync(target.abs)) {
    return res.status(404).json({ error: "File not found." });
  }
  fs.rmSync(target.abs, { force: true });
  return res.json({ ok: true, state: readRepoState(sandboxDir) });
});

app.post("/api/exec", async (req, res) => {
  const sessionId = getSessionId(req);
  const sandboxDir = ensureSandbox(sessionId);
  const rawCmd = (req.body?.command || "").toString().trim();

  if (!rawCmd) {
    return res.status(400).json({ error: "Command cannot be empty." });
  }
  if (!fs.existsSync(VCS_BIN)) {
    return res.status(500).json({ error: "Compiled C++ VCS binary not found on server." });
  }

  let tokens;
  try {
    tokens = tokenizeCommand(rawCmd);
  } catch (err) {
    return res.status(400).json({ error: err.message });
  }

  if (tokens[0] === "vcs" || tokens[0] === "./vcs") {
    tokens.shift();
  }
  if (tokens.length === 0) {
    tokens = ["help"];
  }

  const subcommand = tokens[0];
  if (!ALLOWED_COMMANDS.has(subcommand)) {
    return res.status(400).json({
      error: `Unsupported command '${subcommand}'. Allowed: ${Array.from(ALLOWED_COMMANDS).join(", ")}`,
    });
  }

  // Prevent path escape arguments
  for (const arg of tokens.slice(1)) {
    if (arg.includes("..") || path.isAbsolute(arg)) {
      return res.status(400).json({ error: "Paths must stay inside the isolated sandbox directory." });
    }
  }

  const result = await runVcsBinary(sandboxDir, tokens);
  const state = readRepoState(sandboxDir);

  return res.json({
    sessionId,
    command: `vcs ${tokens.join(" ")}`,
    ...result,
    state,
  });
});

app.post("/api/reset", (req, res) => {
  const sessionId = getSessionId(req);
  const sandboxDir = path.join(SANDBOX_ROOT, sessionId);
  fs.rmSync(sandboxDir, { recursive: true, force: true });
  seedSandbox(sandboxDir);
  return res.json({ sessionId, state: readRepoState(sandboxDir) });
});

if (require.main === module) {
  app.listen(PORT, () => {
    console.log(`VCS C++ demo server running on http://localhost:${PORT} (binary: ${VCS_BIN})`);
  });
}

module.exports = { app, runVcsBinary, VCS_BIN };
