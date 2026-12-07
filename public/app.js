const SESSION_KEY = "vcs_cpp_sandbox_session";
let sessionId = localStorage.getItem(SESSION_KEY) || "";
let activeFile = "";
let cmdHistory = [];
let historyIdx = -1;

const sessionBadge = document.getElementById("sessionBadge");
const headPill = document.getElementById("headPill");
const commitCount = document.getElementById("commitCount");
const stagedSummary = document.getElementById("stagedSummary");
const fileListEl = document.getElementById("fileList");
const activeFileNameEl = document.getElementById("activeFileName");
const fileEditorEl = document.getElementById("fileEditor");
const stageFileBtn = document.getElementById("stageFileBtn");
const saveFileBtn = document.getElementById("saveFileBtn");
const deleteFileBtn = document.getElementById("deleteFileBtn");
const terminalOutput = document.getElementById("terminalOutput");
const terminalForm = document.getElementById("terminalForm");
const cmdInput = document.getElementById("cmdInput");
const commitChainEl = document.getElementById("commitChain");
const archDialog = document.getElementById("archDialog");

function setSessionId(id) {
  sessionId = id;
  localStorage.setItem(SESSION_KEY, id);
  sessionBadge.textContent = `sandbox: ${id.slice(0, 8)}`;
}

function appendTerminal(command, stdout, stderr, durationMs) {
  const entry = document.createElement("div");
  entry.className = "term-entry";

  const cmdRow = document.createElement("div");
  cmdRow.className = "term-cmd";
  const left = document.createElement("span");
  left.textContent = `$ ${command}`;
  const right = document.createElement("span");
  right.className = "term-time";
  right.textContent = durationMs !== undefined ? `${durationMs} ms` : "";
  cmdRow.append(left, right);
  entry.appendChild(cmdRow);

  if (stdout) {
    const out = document.createElement("div");
    out.className = "term-stdout";
    out.textContent = stdout.trimEnd();
    entry.appendChild(out);
  }
  if (stderr) {
    const err = document.createElement("div");
    err.className = "term-stderr";
    err.textContent = stderr.trimEnd();
    entry.appendChild(err);
  }

  terminalOutput.appendChild(entry);
  terminalOutput.scrollTop = terminalOutput.scrollHeight;
}

function renderState(state) {
  if (!state.initialized) {
    headPill.textContent = "HEAD: (uninitialized)";
  } else if (!state.head) {
    headPill.textContent = "HEAD: (no commits)";
  } else {
    headPill.textContent = `HEAD: ${state.head}`;
  }

  const stagedSet = new Set(state.staged || []);
  stagedSummary.textContent = state.staged?.length ? state.staged.join(", ") : "empty";

  fileListEl.innerHTML = "";
  for (const file of state.files || []) {
    const li = document.createElement("li");
    li.className = `file-item${file.path === activeFile ? " active" : ""}`;
    li.onclick = () => openFile(file.path);

    const nameSpan = document.createElement("span");
    nameSpan.textContent = file.path;

    const metaSpan = document.createElement("span");
    metaSpan.className = "file-meta";
    if (stagedSet.has(file.path)) {
      const stagedBadge = document.createElement("span");
      stagedBadge.className = "staged-dot";
      stagedBadge.textContent = "S";
      stagedBadge.title = "Staged in .vcs/staging";
      metaSpan.appendChild(stagedBadge);
    }
    const sizeSpan = document.createElement("span");
    sizeSpan.textContent = `${file.size}B`;
    metaSpan.appendChild(sizeSpan);

    li.append(nameSpan, metaSpan);
    fileListEl.appendChild(li);
  }

  if (activeFile && !(state.files || []).some((f) => f.path === activeFile)) {
    activeFile = "";
    activeFileNameEl.textContent = "Select a file to edit";
    fileEditorEl.value = "";
    fileEditorEl.disabled = true;
    stageFileBtn.disabled = true;
    saveFileBtn.disabled = true;
    deleteFileBtn.disabled = true;
  }

  const commits = state.commits || [];
  commitCount.textContent = `${commits.length} node${commits.length === 1 ? "" : "s"}`;
  commitChainEl.innerHTML = "";

  if (!commits.length) {
    const empty = document.createElement("div");
    empty.className = "empty-state";
    empty.innerHTML = state.initialized
      ? 'Repository initialized. Stage files with <code>vcs add .</code> and run <code>vcs commit -m "Initial"</code>.'
      : 'Run <code>vcs init</code>, stage files with <code>vcs add .</code>, and commit to build the singly linked list.';
    commitChainEl.appendChild(empty);
    return;
  }

  commits.forEach((node, idx) => {
    const card = document.createElement("div");
    const isHead = node.hash === state.head;
    card.className = `commit-node${isHead ? " is-head" : ""}`;

    const top = document.createElement("div");
    top.className = "commit-top";
    const hashEl = document.createElement("span");
    hashEl.className = "commit-hash";
    hashEl.textContent = `[${node.hash}]`;
    top.appendChild(hashEl);

    if (isHead) {
      const headTag = document.createElement("span");
      headTag.className = "head-tag";
      headTag.textContent = "HEAD";
      top.appendChild(headTag);
    }

    const msgEl = document.createElement("div");
    msgEl.className = "commit-msg";
    msgEl.textContent = node.message;

    const subEl = document.createElement("div");
    subEl.className = "commit-sub";
    subEl.textContent = `${node.fileCount} file(s) · ${node.totalBytes} B · ${node.timestamp}`;

    const actions = document.createElement("div");
    actions.className = "commit-actions";

    const showBtn = document.createElement("button");
    showBtn.type = "button";
    showBtn.className = "btn btn-small";
    showBtn.textContent = "Inspect";
    showBtn.onclick = () => executeCommand(`vcs show ${node.hash}`);

    const rollbackBtn = document.createElement("button");
    rollbackBtn.type = "button";
    rollbackBtn.className = "btn btn-small btn-primary";
    rollbackBtn.textContent = "Rollback";
    rollbackBtn.onclick = () => executeCommand(`vcs rollback ${node.hash}`);

    actions.append(showBtn, rollbackBtn);
    card.append(top, msgEl, subEl, actions);
    commitChainEl.appendChild(card);

    if (idx < commits.length - 1) {
      const arrow = document.createElement("div");
      arrow.className = "node-arrow";
      arrow.textContent = "↓ next";
      commitChainEl.appendChild(arrow);
    }
  });
}

async function loadState() {
  const res = await fetch(`/api/state?sessionId=${encodeURIComponent(sessionId)}`);
  const data = await res.json();
  if (data.sessionId) setSessionId(data.sessionId);
  renderState(data.state);
  if (data.state.files?.length && !activeFile) {
    openFile(data.state.files[0].path);
  }
}

async function openFile(relPath) {
  const res = await fetch(
    `/api/file?sessionId=${encodeURIComponent(sessionId)}&path=${encodeURIComponent(relPath)}`
  );
  if (!res.ok) return;
  const data = await res.json();
  activeFile = data.path;
  activeFileNameEl.textContent = data.path;
  fileEditorEl.value = data.content;
  fileEditorEl.disabled = false;
  stageFileBtn.disabled = false;
  saveFileBtn.disabled = false;
  deleteFileBtn.disabled = false;

  document.querySelectorAll(".file-item").forEach((el) => {
    el.classList.toggle("active", el.firstChild?.textContent === activeFile);
  });
}

async function saveActiveFile() {
  if (!activeFile) return;
  const res = await fetch("/api/file", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({
      sessionId,
      path: activeFile,
      content: fileEditorEl.value,
    }),
  });
  const data = await res.json();
  if (res.ok) {
    renderState(data.state);
    appendTerminal(`save ${activeFile}`, `Saved ${activeFile} (${fileEditorEl.value.length} chars).`, "");
  } else {
    appendTerminal(`save ${activeFile}`, "", data.error || "Failed to save file.");
  }
}

async function executeCommand(rawCmd) {
  const trimmed = rawCmd.trim();
  if (!trimmed) return;

  cmdHistory.unshift(trimmed);
  historyIdx = -1;

  const res = await fetch("/api/exec", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ sessionId, command: trimmed }),
  });
  const data = await res.json();

  if (!res.ok) {
    appendTerminal(trimmed, "", data.error || "Command failed.");
    return;
  }

  if (data.sessionId) setSessionId(data.sessionId);
  appendTerminal(data.command, data.stdout, data.stderr, data.durationMs);
  renderState(data.state);

  if (activeFile && (trimmed.includes("rollback") || trimmed.includes("checkout"))) {
    openFile(activeFile);
  }
}

terminalForm.addEventListener("submit", async (e) => {
  e.preventDefault();
  const cmd = cmdInput.value;
  cmdInput.value = "";
  await executeCommand(cmd);
});

cmdInput.addEventListener("keydown", (e) => {
  if (e.key === "ArrowUp" && cmdHistory.length) {
    e.preventDefault();
    historyIdx = Math.min(historyIdx + 1, cmdHistory.length - 1);
    cmdInput.value = cmdHistory[historyIdx];
  } else if (e.key === "ArrowDown") {
    e.preventDefault();
    historyIdx = Math.max(historyIdx - 1, -1);
    cmdInput.value = historyIdx === -1 ? "" : cmdHistory[historyIdx];
  }
});

document.querySelectorAll(".chip").forEach((btn) => {
  btn.addEventListener("click", () => executeCommand(btn.dataset.cmd));
});

saveFileBtn.addEventListener("click", saveActiveFile);

stageFileBtn.addEventListener("click", () => {
  if (activeFile) executeCommand(`vcs add "${activeFile}"`);
});

deleteFileBtn.addEventListener("click", async () => {
  if (!activeFile) return;
  const target = activeFile;
  const res = await fetch(
    `/api/file?sessionId=${encodeURIComponent(sessionId)}&path=${encodeURIComponent(target)}`,
    { method: "DELETE" }
  );
  const data = await res.json();
  if (res.ok) {
    appendTerminal(`rm ${target}`, `Deleted ${target}.`, "");
    renderState(data.state);
  }
});

document.getElementById("newFileBtn").addEventListener("click", async () => {
  const raw = window.prompt("Enter relative file path (e.g., src/module.cpp):");
  if (!raw || !raw.trim()) return;
  const clean = raw.trim();
  const res = await fetch("/api/file", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({
      sessionId,
      path: clean,
      content: `// ${clean}\n`,
    }),
  });
  const data = await res.json();
  if (res.ok) {
    renderState(data.state);
    await openFile(clean);
    appendTerminal(`touch ${clean}`, `Created ${clean}.`, "");
  } else {
    appendTerminal(`touch ${clean}`, "", data.error || "Invalid path.");
  }
});

document.getElementById("resetBtn").addEventListener("click", async () => {
  const res = await fetch("/api/reset", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ sessionId }),
  });
  const data = await res.json();
  activeFile = "";
  terminalOutput.innerHTML = "";
  appendTerminal("sandbox reset", "Reset isolated workspace to starter files.", "");
  renderState(data.state);
  if (data.state.files?.length) openFile(data.state.files[0].path);
});

document.getElementById("archBtn").addEventListener("click", () => archDialog.showModal());
document.getElementById("closeArchBtn").addEventListener("click", () => archDialog.close());

appendTerminal(
  "welcome",
  "Connected to compiled C++ VCS binary. Run 'vcs init' or click the command chips above to begin.",
  ""
);
loadState();
