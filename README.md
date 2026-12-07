# VCS // C++ — Git-Style Version Control System

A Git-style Version Control System engineered in **C++14** using a custom singly linked list for $O(1)$ tail commit history, 8-character hexadecimal commit hashing, low-level binary file I/O with recursive directory snapshots, and deterministic snapshot rollback — paired with a Node.js + Express web sandbox that executes the compiled C++ binary in isolated per-session directories.

## Live Demo

- **Live Web Sandbox:** [https://vcs-cpp.onrender.com/](https://vcs-cpp.onrender.com/) *(Free Render instance may take ~30s to wake after inactivity)*

## Application Preview

![VCS C++ Interactive Sandbox](assets/vcs_demo.png)

## Features

- **Core C++ CLI (`vcs`):** `init`, `add <path | .>`, `status`, `commit -m "<msg>"`, `log`, `rollback <hash>` / `checkout <hash>`, and `show <hash>`.
- **Custom Singly Linked List (`CommitList`):** Maintains `head_` and `tail_` pointers for $O(1)$ tail insertions, constructor overloading on `CommitNode`, deep-copy Rule of Three memory management, and persistent `.vcs/commits.meta` serialization.
- **8-Character Commit Hashes (`HashUtil`):** 64-bit FNV-1a + avalanche mixing over parent hash, timestamp, commit message, and staged manifest with collision checking.
- **Low-Level Binary File I/O & Recursive Snapshots (`FileSystemUtil`):** 64 KB buffered streaming binary copies (`std::ifstream` / `std::ofstream`) and cross-platform `<dirent.h>` / `<sys/stat.h>` directory traversal supporting 10 MB+ files cleanly.
- **Deterministic Rollback:** Clears working tree files (preserving `.vcs/`) and recursively restores `.vcs/commits/<hash>/` back into the working directory.
- **Interactive Web Sandbox:** 3-panel dark developer UI (Sandbox File Explorer, Interactive C++ CLI, and Live Commit Linked List Visualizer) backed directly by the compiled C++ binary (`execFile`) inside isolated temporary sandboxes.

## Architecture

```text
Browser UI (public/index.html, app.js)
   │
   ├── Sandbox File Editor (/api/file) ──► Isolated Temp Directory (/tmp/vcs-cpp-sandboxes/<id>)
   │
   └── Terminal & Visualizer (/api/exec, /api/state)
             │
             ▼
       Express Server (server/server.js)
             │  spawns via execFile (allowlisted commands only)
             ▼
       Compiled C++ Binary (vcs / vcs.exe)
         ├── Repository (init, add, status, commit, log, rollback, show)
         ├── CommitList (O(1) tail insert, .vcs/commits.meta)
         ├── HashUtil (8-char hex commit IDs)
         └── FileSystemUtil (64 KB binary I/O + recursive directory copy)
```

## Technologies Used

- **Core Engine:** C++14 (`g++`), STL, `<dirent.h>`, `<sys/stat.h>`, `<chrono>`
- **Web Backend:** Node.js, Express.js (`execFile` process isolation)
- **Frontend:** Vanilla HTML5, CSS3, JavaScript (3-panel IDE layout)
- **Containerization:** Docker (`node:20-bookworm-slim` + `g++`)

## Local Installation & Usage

### 1. Build and Run the C++ CLI Directly
```bash
# Linux / macOS
g++ -std=c++14 -O2 -Wall -Wextra -I./cpp/include cpp/src/*.cpp -o vcs

# Windows (MinGW)
g++ -std=c++14 -O2 -Wall -Wextra -I./cpp/include cpp/src/*.cpp -o vcs.exe
```

Use the CLI inside any folder:
```bash
./vcs init
./vcs add .
./vcs status
./vcs commit -m "Initial commit"
./vcs log
./vcs rollback <8-char-hash>
```

### 2. Run C++ Unit & Benchmark Tests
```bash
g++ -std=c++14 -O2 -Wall -Wextra -I./cpp/include \
  cpp/src/CommitList.cpp cpp/src/HashUtil.cpp cpp/src/FileSystemUtil.cpp cpp/src/Repository.cpp \
  cpp/tests/test_vcs.cpp -o test_vcs
./test_vcs
```

Verified local benchmark (`MinGW g++ 6.3.0 -O2`):
- **11 MB file commit:** `24.23 ms`
- **100 consecutive commits average latency:** `28.04 ms`

### 3. Run the Interactive Web Sandbox
```bash
cd server
npm install
npm test
npm start
```
Open `http://localhost:3001` in your browser.

## Deployment (Docker — Render / Hugging Face Spaces)

This repository includes a production `Dockerfile` that compiles `vcs` inside Linux and starts the Express sandbox on `PORT` (default `7860`):
- **Render (Free Web Service):** Connect `swathi-12-S/vcs-cpp`, choose **Docker** runtime, and deploy.
- **Hugging Face Spaces (Docker SDK):** Create a Docker Space from `swathi-12-S/vcs-cpp` (exposes port `7860`).

## Known Limitations

- Stores full snapshots per commit directory (`.vcs/commits/<hash>/`) rather than content-addressed delta/zlib compression, trading disk space for simple, deterministic rollback.
- Models linear commit history (single `HEAD` pointer) without branching/merging (`branch`, `merge`).
- Web sandbox sessions use ephemeral server temp storage (auto-cleaned after 2 hours of inactivity) and cap uploaded sandbox files at 512 KB.
