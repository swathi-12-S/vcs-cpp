#ifndef FILE_SYSTEM_UTIL_HPP
#define FILE_SYSTEM_UTIL_HPP

#include <string>
#include <vector>

struct FileStats {
    int fileCount;
    long long totalBytes;

    FileStats() : fileCount(0), totalBytes(0) {}
};

class FileSystemUtil {
public:
    static std::string joinPath(const std::string& base, const std::string& child);
    static std::string parentDir(const std::string& path);
    static bool exists(const std::string& path);
    static bool isDirectory(const std::string& path);
    static bool isRegularFile(const std::string& path);

    static bool createDirectorySingle(const std::string& path);
    static bool createDirectories(const std::string& path);

    // Low-level binary file I/O using 64KB chunked streaming
    static bool copyFileBinary(const std::string& srcPath, const std::string& dstPath);
    static bool readFileText(const std::string& path, std::string& outContent);
    static bool writeFileText(const std::string& path, const std::string& content);
    static bool filesEqualBinary(const std::string& pathA, const std::string& pathB);
    static long long fileSize(const std::string& path);

    // Recursive directory operations (skipping excludedDirName like ".vcs")
    static bool copyDirectoryRecursive(
        const std::string& srcDir,
        const std::string& dstDir,
        const std::string& excludedDirName = ""
    );
    static bool clearDirectoryContents(
        const std::string& dirPath,
        const std::string& excludedDirName = ""
    );
    static bool listFilesRecursive(
        const std::string& rootDir,
        std::vector<std::string>& outRelativePaths,
        const std::string& excludedDirName = ""
    );
    static FileStats computeDirectoryStats(
        const std::string& rootDir,
        const std::string& excludedDirName = ""
    );
};

#endif
