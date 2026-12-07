#include "Repository.hpp"
#include "FileSystemUtil.hpp"
#include "HashUtil.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>

Repository::Repository(const std::string& workingDirectory)
    : rootDir_(workingDirectory),
      vcsDir_(FileSystemUtil::joinPath(workingDirectory, ".vcs")),
      stagingDir_(FileSystemUtil::joinPath(vcsDir_, "staging")),
      commitsDir_(FileSystemUtil::joinPath(vcsDir_, "commits")),
      indexFile_(FileSystemUtil::joinPath(vcsDir_, "index.txt")),
      metaFile_(FileSystemUtil::joinPath(vcsDir_, "commits.meta")) {}

bool Repository::ensureInitialized(std::string& outError) const {
    if (!FileSystemUtil::isDirectory(vcsDir_)) {
        outError = "Not a VCS repository (missing .vcs directory). Run 'vcs init' first.";
        return false;
    }
    return true;
}

bool Repository::loadHistory() {
    if (!FileSystemUtil::exists(metaFile_)) {
        history_.clear();
        history_.setHeadRef("");
        return true;
    }
    return history_.loadFromFile(metaFile_);
}

bool Repository::saveHistory() const {
    return history_.saveToFile(metaFile_);
}

std::string Repository::currentTimestamp() const {
    std::time_t now = std::time(nullptr);
    std::tm tmBuf;
#ifdef _WIN32
    std::tm* gmt = std::gmtime(&now);
    if (gmt != nullptr) {
        tmBuf = *gmt;
    }
#else
    gmtime_r(&now, &tmBuf);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S UTC", &tmBuf);
    return std::string(buf);
}

std::string Repository::normalizeRelativePath(const std::string& inputPath) const {
    std::string clean = inputPath;
    for (std::size_t i = 0; i < clean.size(); ++i) {
        if (clean[i] == '\\') {
            clean[i] = '/';
        }
    }
    while (clean.compare(0, 2, "./") == 0) {
        clean.erase(0, 2);
    }
    while (!clean.empty() && clean[0] == '/') {
        clean.erase(0, 1);
    }
    if (clean.find("..") != std::string::npos || clean == ".vcs" || clean.compare(0, 5, ".vcs/") == 0) {
        return "";
    }
    return clean;
}

int Repository::init() {
    if (FileSystemUtil::isDirectory(vcsDir_)) {
        std::cout << "Repository already initialized in " << vcsDir_ << "\n";
        return 0;
    }

    if (!FileSystemUtil::createDirectories(stagingDir_) ||
        !FileSystemUtil::createDirectories(commitsDir_)) {
        std::cerr << "Error: Failed to create .vcs directory structure.\n";
        return 1;
    }

    if (!FileSystemUtil::writeFileText(indexFile_, "")) {
        std::cerr << "Error: Failed to initialize staging index.\n";
        return 1;
    }

    history_.clear();
    history_.setHeadRef("");
    if (!saveHistory()) {
        std::cerr << "Error: Failed to write commit metadata.\n";
        return 1;
    }

    std::cout << "Initialized empty VCS repository in .vcs/\n";
    return 0;
}

int Repository::add(const std::string& targetPath) {
    std::string err;
    if (!ensureInitialized(err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }

    if (targetPath == "." || targetPath == "./") {
        FileSystemUtil::clearDirectoryContents(stagingDir_);
        if (!FileSystemUtil::copyDirectoryRecursive(rootDir_, stagingDir_, ".vcs")) {
            std::cerr << "Error: Failed to stage working directory files.\n";
            return 1;
        }
    } else {
        std::string rel = normalizeRelativePath(targetPath);
        if (rel.empty()) {
            std::cerr << "Error: Invalid path '" << targetPath << "'.\n";
            return 1;
        }
        std::string src = FileSystemUtil::joinPath(rootDir_, rel);
        std::string dst = FileSystemUtil::joinPath(stagingDir_, rel);

        if (!FileSystemUtil::exists(src)) {
            std::cerr << "Error: Path '" << rel << "' does not exist.\n";
            return 1;
        }
        if (FileSystemUtil::isDirectory(src)) {
            if (!FileSystemUtil::copyDirectoryRecursive(src, dst, ".vcs")) {
                std::cerr << "Error: Failed to stage directory '" << rel << "'.\n";
                return 1;
            }
        } else {
            if (!FileSystemUtil::copyFileBinary(src, dst)) {
                std::cerr << "Error: Failed to stage file '" << rel << "'.\n";
                return 1;
            }
        }
    }

    std::vector<std::string> stagedFiles;
    FileSystemUtil::listFilesRecursive(stagingDir_, stagedFiles);
    std::ostringstream indexContent;
    for (std::size_t i = 0; i < stagedFiles.size(); ++i) {
        indexContent << stagedFiles[i] << "\n";
    }
    FileSystemUtil::writeFileText(indexFile_, indexContent.str());

    std::cout << "Staged " << stagedFiles.size() << " file(s) in .vcs/staging/.\n";
    return 0;
}

int Repository::status() {
    std::string err;
    if (!ensureInitialized(err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }
    loadHistory();

    std::vector<std::string> workingFiles;
    std::vector<std::string> stagedFiles;
    std::vector<std::string> headFiles;

    FileSystemUtil::listFilesRecursive(rootDir_, workingFiles, ".vcs");
    FileSystemUtil::listFilesRecursive(stagingDir_, stagedFiles);

    std::string headHash = history_.getHeadRef();
    std::string headSnapshotDir = headHash.empty() ? "" : FileSystemUtil::joinPath(commitsDir_, headHash);
    if (!headSnapshotDir.empty() && FileSystemUtil::isDirectory(headSnapshotDir)) {
        FileSystemUtil::listFilesRecursive(headSnapshotDir, headFiles);
    }

    std::set<std::string> stagedSet(stagedFiles.begin(), stagedFiles.end());
    std::set<std::string> headSet(headFiles.begin(), headFiles.end());

    std::vector<std::string> modified;
    std::vector<std::string> untracked;

    for (std::size_t i = 0; i < workingFiles.size(); ++i) {
        const std::string& rel = workingFiles[i];
        std::string workFile = FileSystemUtil::joinPath(rootDir_, rel);

        if (stagedSet.count(rel)) {
            std::string stageFile = FileSystemUtil::joinPath(stagingDir_, rel);
            if (!FileSystemUtil::filesEqualBinary(workFile, stageFile)) {
                modified.push_back(rel);
            }
        } else if (headSet.count(rel)) {
            std::string headFile = FileSystemUtil::joinPath(headSnapshotDir, rel);
            if (!FileSystemUtil::filesEqualBinary(workFile, headFile)) {
                modified.push_back(rel);
            }
        } else {
            untracked.push_back(rel);
        }
    }

    std::cout << "HEAD: " << (headHash.empty() ? "(none)" : headHash) << "\n";
    std::cout << "Commits in history: " << history_.size() << "\n\n";

    std::cout << "Staged files (" << stagedFiles.size() << "):\n";
    if (stagedFiles.empty()) {
        std::cout << "  (none)\n";
    } else {
        for (std::size_t i = 0; i < stagedFiles.size(); ++i) {
            std::cout << "  + " << stagedFiles[i] << "\n";
        }
    }

    std::cout << "\nModified (not staged) (" << modified.size() << "):\n";
    if (modified.empty()) {
        std::cout << "  (none)\n";
    } else {
        for (std::size_t i = 0; i < modified.size(); ++i) {
            std::cout << "  M " << modified[i] << "\n";
        }
    }

    std::cout << "\nUntracked files (" << untracked.size() << "):\n";
    if (untracked.empty()) {
        std::cout << "  (none)\n";
    } else {
        for (std::size_t i = 0; i < untracked.size(); ++i) {
            std::cout << "  ? " << untracked[i] << "\n";
        }
    }
    return 0;
}

int Repository::commit(const std::string& message) {
    std::string err;
    if (!ensureInitialized(err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }
    if (message.empty()) {
        std::cerr << "Error: Commit message cannot be empty. Use: vcs commit -m \"message\"\n";
        return 1;
    }

    std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
    loadHistory();

    std::vector<std::string> stagedFiles;
    FileSystemUtil::listFilesRecursive(stagingDir_, stagedFiles);
    if (stagedFiles.empty()) {
        std::cerr << "Nothing staged to commit. Use 'vcs add <file>' or 'vcs add .' first.\n";
        return 1;
    }

    std::string parentHash = history_.getHeadRef();
    std::string timestamp = currentTimestamp();
    std::ostringstream manifest;
    for (std::size_t i = 0; i < stagedFiles.size(); ++i) {
        manifest << stagedFiles[i] << ":" << FileSystemUtil::fileSize(FileSystemUtil::joinPath(stagingDir_, stagedFiles[i])) << ";";
    }

    unsigned int salt = static_cast<unsigned int>(history_.size());
    std::string newHash = HashUtil::generateCommitHash(parentHash, message, timestamp, manifest.str(), salt);
    while (history_.containsHash(newHash)) {
        ++salt;
        newHash = HashUtil::generateCommitHash(parentHash, message, timestamp, manifest.str(), salt);
    }

    std::string newCommitDir = FileSystemUtil::joinPath(commitsDir_, newHash);
    if (!FileSystemUtil::createDirectories(newCommitDir)) {
        std::cerr << "Error: Failed to create commit snapshot directory.\n";
        return 1;
    }

    // Carry forward parent commit files first so partial staging yields complete snapshots
    if (!parentHash.empty()) {
        std::string parentDir = FileSystemUtil::joinPath(commitsDir_, parentHash);
        if (FileSystemUtil::isDirectory(parentDir)) {
            if (!FileSystemUtil::copyDirectoryRecursive(parentDir, newCommitDir)) {
                std::cerr << "Error: Failed to inherit parent commit snapshot.\n";
                return 1;
            }
        }
    }

    // Overlay staged files onto the new snapshot
    if (!FileSystemUtil::copyDirectoryRecursive(stagingDir_, newCommitDir)) {
        std::cerr << "Error: Failed to write staged files to commit snapshot.\n";
        return 1;
    }

    FileStats stats = FileSystemUtil::computeDirectoryStats(newCommitDir);

    // O(1) tail insertion into custom singly linked list
    history_.append(newHash, message, timestamp, stats.fileCount, stats.totalBytes);
    history_.setHeadRef(newHash);
    if (!saveHistory()) {
        std::cerr << "Error: Failed to persist commit metadata.\n";
        return 1;
    }

    FileSystemUtil::clearDirectoryContents(stagingDir_);
    FileSystemUtil::writeFileText(indexFile_, "");

    std::chrono::steady_clock::time_point endTime = std::chrono::steady_clock::now();
    double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

    std::cout << "[" << newHash << "] " << message << "\n"
              << "Snapshot: " << stats.fileCount << " file(s), "
              << stats.totalBytes << " bytes | Latency: "
              << std::fixed << std::setprecision(2) << elapsedMs << " ms\n";
    return 0;
}

int Repository::log() {
    std::string err;
    if (!ensureInitialized(err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }
    loadHistory();

    if (history_.empty()) {
        std::cout << "No commits yet.\n";
        return 0;
    }

    const std::string& headHash = history_.getHeadRef();
    const CommitNode* cur = history_.head();
    int index = 1;

    while (cur != nullptr) {
        bool isHead = (cur->hash == headHash);
        std::cout << "#" << index << "  commit " << cur->hash;
        if (isHead) {
            std::cout << " (HEAD)";
        }
        std::cout << "\n";
        std::cout << "    Date:    " << cur->timestamp << "\n";
        std::cout << "    Files:   " << cur->fileCount << " (" << cur->totalBytes << " bytes)\n";
        std::cout << "    Message: " << cur->message << "\n";
        if (cur->next != nullptr) {
            std::cout << "      |\n      v\n";
        }
        cur = cur->next;
        ++index;
    }
    return 0;
}

int Repository::rollback(const std::string& hashOrPrefix) {
    std::string err;
    if (!ensureInitialized(err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }
    loadHistory();

    const CommitNode* target = history_.findByHash(hashOrPrefix);
    if (target == nullptr) {
        std::cerr << "Error: Commit '" << hashOrPrefix << "' not found (or ambiguous prefix).\n";
        return 1;
    }

    std::string snapshotDir = FileSystemUtil::joinPath(commitsDir_, target->hash);
    if (!FileSystemUtil::isDirectory(snapshotDir)) {
        std::cerr << "Error: Snapshot directory missing for commit " << target->hash << ".\n";
        return 1;
    }

    std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();

    if (!FileSystemUtil::clearDirectoryContents(rootDir_, ".vcs")) {
        std::cerr << "Error: Failed to clean working directory before rollback.\n";
        return 1;
    }
    if (!FileSystemUtil::copyDirectoryRecursive(snapshotDir, rootDir_)) {
        std::cerr << "Error: Failed to restore snapshot files.\n";
        return 1;
    }

    FileSystemUtil::clearDirectoryContents(stagingDir_);
    FileSystemUtil::writeFileText(indexFile_, "");

    history_.setHeadRef(target->hash);
    saveHistory();

    std::chrono::steady_clock::time_point endTime = std::chrono::steady_clock::now();
    double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

    std::cout << "Rolled back working directory to commit [" << target->hash << "] \""
              << target->message << "\"\n"
              << "Restored " << target->fileCount << " file(s) in "
              << std::fixed << std::setprecision(2) << elapsedMs << " ms.\n";
    return 0;
}

int Repository::show(const std::string& hashOrPrefix) {
    std::string err;
    if (!ensureInitialized(err)) {
        std::cerr << "Error: " << err << "\n";
        return 1;
    }
    loadHistory();

    const CommitNode* target = history_.findByHash(hashOrPrefix);
    if (target == nullptr) {
        std::cerr << "Error: Commit '" << hashOrPrefix << "' not found.\n";
        return 1;
    }

    std::string snapshotDir = FileSystemUtil::joinPath(commitsDir_, target->hash);
    std::vector<std::string> files;
    FileSystemUtil::listFilesRecursive(snapshotDir, files);

    std::cout << "Commit:  " << target->hash << "\n";
    std::cout << "Date:    " << target->timestamp << "\n";
    std::cout << "Message: " << target->message << "\n";
    std::cout << "Files (" << files.size() << "):\n";
    for (std::size_t i = 0; i < files.size(); ++i) {
        long long sz = FileSystemUtil::fileSize(FileSystemUtil::joinPath(snapshotDir, files[i]));
        std::cout << "  - " << files[i] << " (" << sz << " bytes)\n";
    }
    return 0;
}
