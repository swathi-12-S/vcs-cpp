#include <iostream>
#include <string>

#include "Repository.hpp"

static void printUsage() {
    std::cout
        << "Git-Style Version Control System (C++)\n"
        << "Usage:\n"
        << "  vcs init                   Initialize .vcs repository\n"
        << "  vcs add <path | .>         Stage file or directory\n"
        << "  vcs status                 Show staged, modified, and untracked files\n"
        << "  vcs commit -m \"<msg>\"      Create a snapshot commit (O(1) tail insert)\n"
        << "  vcs log                    Display linear commit history\n"
        << "  vcs rollback <hash>        Restore working tree to commit snapshot\n"
        << "  vcs checkout <hash>        Alias for rollback\n"
        << "  vcs show <hash>            Inspect files stored in a commit snapshot\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage();
        return 0;
    }

    std::string cmd = argv[1];
    Repository repo(".");

    if (cmd == "init") {
        return repo.init();
    }
    if (cmd == "add") {
        if (argc < 3) {
            std::cerr << "Error: Missing target path. Example: vcs add .\n";
            return 1;
        }
        return repo.add(argv[2]);
    }
    if (cmd == "status") {
        return repo.status();
    }
    if (cmd == "commit") {
        std::string message;
        for (int i = 2; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "-m" && i + 1 < argc) {
                message = argv[i + 1];
                break;
            }
        }
        return repo.commit(message);
    }
    if (cmd == "log") {
        return repo.log();
    }
    if (cmd == "rollback" || cmd == "checkout") {
        if (argc < 3) {
            std::cerr << "Error: Missing commit hash. Example: vcs rollback <8-char-hash>\n";
            return 1;
        }
        return repo.rollback(argv[2]);
    }
    if (cmd == "show") {
        if (argc < 3) {
            std::cerr << "Error: Missing commit hash. Example: vcs show <8-char-hash>\n";
            return 1;
        }
        return repo.show(argv[2]);
    }
    if (cmd == "--help" || cmd == "-h" || cmd == "help") {
        printUsage();
        return 0;
    }

    std::cerr << "Unknown command '" << cmd << "'. Run 'vcs help' for usage.\n";
    return 1;
}
