#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "CommitList.hpp"
#include "FileSystemUtil.hpp"
#include "HashUtil.hpp"
#include "Repository.hpp"

static void testCommitListAndHashing() {
    CommitList list;
    assert(list.empty());
    list.append("abcd1234", "Initial commit", "2026-01-01 00:00:00 UTC", 1, 128);
    list.append("ef567890", "Second commit", "2026-01-01 00:01:00 UTC", 2, 256);
    assert(list.size() == 2);
    assert(list.head()->hash == "abcd1234");
    assert(list.tail()->hash == "ef567890");
    assert(list.findByHash("abcd") != nullptr);
    assert(list.findByHash("ef567890")->message == "Second commit");

    // Copy constructor safety (Rule of Three)
    CommitList copied(list);
    assert(copied.size() == 2);
    assert(copied.tail()->hash == "ef567890");

    std::string h1 = HashUtil::generateCommitHash("", "msg1", "t1", "f1:10;", 0);
    std::string h2 = HashUtil::generateCommitHash("", "msg2", "t1", "f1:10;", 0);
    assert(h1.size() == 8);
    assert(h2.size() == 8);
    assert(h1 != h2);
    std::cout << "[PASS] CommitList O(1) tail insert, Rule of Three, and 8-char HashUtil\n";
}

static void testRepositoryLifecycleAndBenchmark() {
    std::string sandbox = "./_cpp_test_sandbox";
    FileSystemUtil::clearDirectoryContents(sandbox);
    FileSystemUtil::createDirectories(sandbox);

    Repository repo(sandbox);
    assert(repo.init() == 0);

    // Create sample files and commit v1
    assert(FileSystemUtil::writeFileText(FileSystemUtil::joinPath(sandbox, "main.cpp"), "int main(){return 1;}\n"));
    assert(FileSystemUtil::writeFileText(FileSystemUtil::joinPath(sandbox, "src/util.txt"), "v1\n"));
    assert(repo.add(".") == 0);
    assert(repo.commit("Initial commit") == 0);

    // Load commits.meta to fetch v1 hash
    CommitList meta1;
    assert(meta1.loadFromFile(FileSystemUtil::joinPath(sandbox, ".vcs/commits.meta")));
    assert(meta1.size() == 1);
    std::string hashV1 = meta1.head()->hash;

    // Modify file, add untracked file, commit v2
    assert(FileSystemUtil::writeFileText(FileSystemUtil::joinPath(sandbox, "main.cpp"), "int main(){return 2;}\n"));
    assert(FileSystemUtil::writeFileText(FileSystemUtil::joinPath(sandbox, "extra.txt"), "v2 extra\n"));
    assert(repo.add(".") == 0);
    assert(repo.commit("Update main and add extra") == 0);

    // Rollback to v1 and verify deterministic snapshot recovery
    assert(repo.rollback(hashV1) == 0);
    std::string restoredMain;
    assert(FileSystemUtil::readFileText(FileSystemUtil::joinPath(sandbox, "main.cpp"), restoredMain));
    assert(restoredMain == "int main(){return 1;}\n");
    assert(!FileSystemUtil::exists(FileSystemUtil::joinPath(sandbox, "extra.txt")));

    // Benchmark 100+ commits + 11MB file
    std::string bigData(11 * 1024 * 1024, 'A');
    assert(FileSystemUtil::writeFileText(FileSystemUtil::joinPath(sandbox, "large_blob.bin"), bigData));
    assert(repo.add("large_blob.bin") == 0);

    std::chrono::steady_clock::time_point bigStart = std::chrono::steady_clock::now();
    assert(repo.commit("Commit 11MB file") == 0);
    double bigMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - bigStart).count();

    // Remove 11MB file before 100 small commits to measure pure commit overhead cleanly
    std::remove(FileSystemUtil::joinPath(sandbox, "large_blob.bin").c_str());
    double totalSmallMs = 0.0;
    for (int i = 0; i < 100; ++i) {
        std::ostringstream ss;
        ss << "version " << i << "\n";
        assert(FileSystemUtil::writeFileText(FileSystemUtil::joinPath(sandbox, "main.cpp"), ss.str()));
        assert(repo.add("main.cpp") == 0);
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        assert(repo.commit("Batch commit") == 0);
        totalSmallMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }

    CommitList finalMeta;
    assert(finalMeta.loadFromFile(FileSystemUtil::joinPath(sandbox, ".vcs/commits.meta")));
    assert(finalMeta.size() == 103);

    std::cout << "[PASS] Lifecycle + deterministic rollback + 11MB commit ("
              << std::fixed << std::setprecision(2) << bigMs << " ms) + 100 commits avg ("
              << (totalSmallMs / 100.0) << " ms)\n";

    FileSystemUtil::clearDirectoryContents(sandbox);
}

int main() {
    testCommitListAndHashing();
    testRepositoryLifecycleAndBenchmark();
    return 0;
}
