const assert = require("assert");
const http = require("http");
const { app } = require("../server");

function request(port, method, urlPath, body) {
  return new Promise((resolve, reject) => {
    const payload = body ? JSON.stringify(body) : null;
    const req = http.request(
      {
        hostname: "127.0.0.1",
        port,
        path: urlPath,
        method,
        headers: payload
          ? { "Content-Type": "application/json", "Content-Length": Buffer.byteLength(payload) }
          : {},
      },
      (res) => {
        let data = "";
        res.on("data", (chunk) => (data += chunk));
        res.on("end", () => {
          try {
            resolve({ status: res.statusCode, json: JSON.parse(data) });
          } catch (e) {
            resolve({ status: res.statusCode, raw: data });
          }
        });
      }
    );
    req.on("error", reject);
    if (payload) req.write(payload);
    req.end();
  });
}

async function runTests() {
  const server = app.listen(0);
  const { port } = server.address();

  try {
    const sessionId = "api_test_session_01";
    await request(port, "POST", "/api/reset", { sessionId });

    const health = await request(port, "GET", "/api/health");
    assert.strictEqual(health.status, 200);
    assert.strictEqual(health.json.ok, true);

    const initRes = await request(port, "POST", "/api/exec", { sessionId, command: "vcs init" });
    assert.strictEqual(initRes.status, 200);
    assert.strictEqual(initRes.json.exitCode, 0);
    assert.strictEqual(initRes.json.state.initialized, true);

    const addRes = await request(port, "POST", "/api/exec", { sessionId, command: "vcs add ." });
    assert.strictEqual(addRes.status, 200);
    assert.ok(addRes.json.state.staged.length >= 3);

    const c1Res = await request(port, "POST", "/api/exec", { sessionId, command: 'vcs commit -m "First commit"' });
    assert.strictEqual(c1Res.status, 200);
    assert.strictEqual(c1Res.json.state.commits.length, 1);
    const hash1 = c1Res.json.state.commits[0].hash;
    assert.strictEqual(hash1.length, 8);

    // Edit file & create second commit
    await request(port, "POST", "/api/file", { sessionId, path: "notes.txt", content: "Updated notes v2" });
    await request(port, "POST", "/api/exec", { sessionId, command: "vcs add ." });
    const c2Res = await request(port, "POST", "/api/exec", { sessionId, command: 'vcs commit -m "Second commit"' });
    assert.strictEqual(c2Res.json.state.commits.length, 2);

    // Rollback to hash1 and verify file contents restored
    const rbRes = await request(port, "POST", "/api/exec", { sessionId, command: `vcs rollback ${hash1}` });
    assert.strictEqual(rbRes.status, 200);
    assert.strictEqual(rbRes.json.state.head, hash1);

    const fileRes = await request(port, "GET", `/api/file?sessionId=${sessionId}&path=notes.txt`);
    assert.ok(fileRes.json.content.includes("Version 1 notes"));

    // Security check: reject disallowed command and path traversal
    const badCmd = await request(port, "POST", "/api/exec", { sessionId, command: "rm -rf /" });
    assert.strictEqual(badCmd.status, 400);

    const badPath = await request(port, "POST", "/api/file", { sessionId, path: "../escape.txt", content: "nope" });
    assert.strictEqual(badPath.status, 400);

    console.log("[PASS] Express API + real C++ binary integration & security tests passed.");
  } finally {
    server.close();
  }
}

runTests().catch((err) => {
  console.error(err);
  process.exit(1);
});
