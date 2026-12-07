#include "FileSystemUtil.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0755)
#define RMDIR(p) rmdir(p)
#endif

static std::string normalizeSlashes(std::string p) {
    for (std::size_t i = 0; i < p.size(); ++i) {
        if (p[i] == '\\') {
            p[i] = '/';
        }
    }
    while (p.size() > 1 && p[p.size() - 1] == '/') {
        p.erase(p.size() - 1);
    }
    return p;
}

std::string FileSystemUtil::joinPath(const std::string& base, const std::string& child) {
    std::string b = normalizeSlashes(base);
    std::string c = normalizeSlashes(child);
    if (b.empty()) return c;
    if (c.empty()) return b;
    if (c[0] == '/') c.erase(0, 1);
    return b + "/" + c;
}

std::string FileSystemUtil::parentDir(const std::string& path) {
    std::string p = normalizeSlashes(path);
    std::size_t pos = p.find_last_of('/');
    if (pos == std::string::npos) {
        return "";
    }
    return p.substr(0, pos);
}

bool FileSystemUtil::exists(const std::string& path) {
    struct stat st;
    return stat(normalizeSlashes(path).c_str(), &st) == 0;
}

bool FileSystemUtil::isDirectory(const std::string& path) {
    struct stat st;
    if (stat(normalizeSlashes(path).c_str(), &st) != 0) {
        return false;
    }
    return S_ISDIR(st.st_mode);
}

bool FileSystemUtil::isRegularFile(const std::string& path) {
    struct stat st;
    if (stat(normalizeSlashes(path).c_str(), &st) != 0) {
        return false;
    }
    return S_ISREG(st.st_mode);
}

long long FileSystemUtil::fileSize(const std::string& path) {
    struct stat st;
    if (stat(normalizeSlashes(path).c_str(), &st) != 0) {
        return 0;
    }
    return static_cast<long long>(st.st_size);
}

bool FileSystemUtil::createDirectorySingle(const std::string& path) {
    std::string norm = normalizeSlashes(path);
    if (norm.empty()) return false;
    if (isDirectory(norm)) return true;
    return MKDIR(norm.c_str()) == 0;
}

bool FileSystemUtil::createDirectories(const std::string& path) {
    std::string norm = normalizeSlashes(path);
    if (norm.empty()) return false;
    if (isDirectory(norm)) return true;

    std::string current;
    std::size_t start = 0;
    if (norm.size() >= 2 && norm[1] == ':') {
        current = norm.substr(0, 2);
        start = 2;
    } else if (norm[0] == '/') {
        current = "/";
        start = 1;
    }

    while (start < norm.size()) {
        std::size_t nextSlash = norm.find('/', start);
        std::string part = (nextSlash == std::string::npos)
            ? norm.substr(start)
            : norm.substr(start, nextSlash - start);
        if (!part.empty()) {
            if (current.empty() || current == "/") {
                current += part;
            } else {
                current += "/" + part;
            }
            if (!isDirectory(current)) {
                if (!createDirectorySingle(current)) {
                    return false;
                }
            }
        }
        if (nextSlash == std::string::npos) break;
        start = nextSlash + 1;
    }
    return true;
}

bool FileSystemUtil::copyFileBinary(const std::string& srcPath, const std::string& dstPath) {
    std::string parent = parentDir(dstPath);
    if (!parent.empty() && !createDirectories(parent)) {
        return false;
    }

    std::ifstream in(srcPath.c_str(), std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    std::ofstream out(dstPath.c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    const std::size_t bufferSize = 65536;
    std::vector<char> buffer(bufferSize);
    while (in) {
        in.read(&buffer[0], static_cast<std::streamsize>(bufferSize));
        std::streamsize bytesRead = in.gcount();
        if (bytesRead > 0) {
            out.write(&buffer[0], bytesRead);
            if (!out) {
                return false;
            }
        }
    }
    return out.good();
}

bool FileSystemUtil::readFileText(const std::string& path, std::string& outContent) {
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    outContent.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return true;
}

bool FileSystemUtil::writeFileText(const std::string& path, const std::string& content) {
    std::string parent = parentDir(path);
    if (!parent.empty() && !createDirectories(parent)) {
        return false;
    }
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    return out.good();
}

bool FileSystemUtil::filesEqualBinary(const std::string& pathA, const std::string& pathB) {
    if (fileSize(pathA) != fileSize(pathB)) {
        return false;
    }
    std::ifstream a(pathA.c_str(), std::ios::binary);
    std::ifstream b(pathB.c_str(), std::ios::binary);
    if (!a.is_open() || !b.is_open()) {
        return false;
    }

    const std::size_t bufferSize = 65536;
    std::vector<char> bufA(bufferSize);
    std::vector<char> bufB(bufferSize);

    while (a && b) {
        a.read(&bufA[0], static_cast<std::streamsize>(bufferSize));
        b.read(&bufB[0], static_cast<std::streamsize>(bufferSize));
        std::streamsize readA = a.gcount();
        std::streamsize readB = b.gcount();
        if (readA != readB) {
            return false;
        }
        if (readA > 0 && std::memcmp(&bufA[0], &bufB[0], static_cast<std::size_t>(readA)) != 0) {
            return false;
        }
    }
    return true;
}

bool FileSystemUtil::copyDirectoryRecursive(
    const std::string& srcDir,
    const std::string& dstDir,
    const std::string& excludedDirName
) {
    if (!isDirectory(srcDir)) {
        return false;
    }
    if (!createDirectories(dstDir)) {
        return false;
    }

    DIR* dir = opendir(srcDir.c_str());
    if (dir == nullptr) {
        return false;
    }

    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") {
            continue;
        }
        if (!excludedDirName.empty() && name == excludedDirName) {
            continue;
        }

        std::string srcChild = joinPath(srcDir, name);
        std::string dstChild = joinPath(dstDir, name);

        if (isDirectory(srcChild)) {
            if (!copyDirectoryRecursive(srcChild, dstChild, excludedDirName)) {
                closedir(dir);
                return false;
            }
        } else if (isRegularFile(srcChild)) {
            if (!copyFileBinary(srcChild, dstChild)) {
                closedir(dir);
                return false;
            }
        }
    }

    closedir(dir);
    return true;
}

bool FileSystemUtil::clearDirectoryContents(
    const std::string& dirPath,
    const std::string& excludedDirName
) {
    if (!isDirectory(dirPath)) {
        return false;
    }

    DIR* dir = opendir(dirPath.c_str());
    if (dir == nullptr) {
        return false;
    }

    std::vector<std::string> entries;
    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") {
            continue;
        }
        if (!excludedDirName.empty() && name == excludedDirName) {
            continue;
        }
        entries.push_back(name);
    }
    closedir(dir);

    for (std::size_t i = 0; i < entries.size(); ++i) {
        std::string child = joinPath(dirPath, entries[i]);
        if (isDirectory(child)) {
            if (!clearDirectoryContents(child, "")) {
                return false;
            }
            if (RMDIR(child.c_str()) != 0) {
                return false;
            }
        } else {
            if (std::remove(child.c_str()) != 0) {
                return false;
            }
        }
    }
    return true;
}

static void listFilesHelper(
    const std::string& currentDir,
    const std::string& relPrefix,
    std::vector<std::string>& outPaths,
    const std::string& excludedDirName
) {
    DIR* dir = opendir(currentDir.c_str());
    if (dir == nullptr) {
        return;
    }

    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") {
            continue;
        }
        if (relPrefix.empty() && !excludedDirName.empty() && name == excludedDirName) {
            continue;
        }

        std::string fullChild = FileSystemUtil::joinPath(currentDir, name);
        std::string relChild = relPrefix.empty() ? name : (relPrefix + "/" + name);

        if (FileSystemUtil::isDirectory(fullChild)) {
            listFilesHelper(fullChild, relChild, outPaths, excludedDirName);
        } else if (FileSystemUtil::isRegularFile(fullChild)) {
            outPaths.push_back(relChild);
        }
    }
    closedir(dir);
}

bool FileSystemUtil::listFilesRecursive(
    const std::string& rootDir,
    std::vector<std::string>& outRelativePaths,
    const std::string& excludedDirName
) {
    outRelativePaths.clear();
    if (!isDirectory(rootDir)) {
        return false;
    }
    listFilesHelper(rootDir, "", outRelativePaths, excludedDirName);
    std::sort(outRelativePaths.begin(), outRelativePaths.end());
    return true;
}

FileStats FileSystemUtil::computeDirectoryStats(
    const std::string& rootDir,
    const std::string& excludedDirName
) {
    FileStats stats;
    std::vector<std::string> files;
    if (!listFilesRecursive(rootDir, files, excludedDirName)) {
        return stats;
    }
    stats.fileCount = static_cast<int>(files.size());
    for (std::size_t i = 0; i < files.size(); ++i) {
        stats.totalBytes += fileSize(joinPath(rootDir, files[i]));
    }
    return stats;
}
