#ifndef REPOSITORY_HPP
#define REPOSITORY_HPP

#include <string>
#include <vector>
#include "CommitList.hpp"

class Repository {
private:
    std::string rootDir_;
    std::string vcsDir_;
    std::string stagingDir_;
    std::string commitsDir_;
    std::string indexFile_;
    std::string metaFile_;
    CommitList history_;

    bool ensureInitialized(std::string& outError) const;
    bool loadHistory();
    bool saveHistory() const;
    std::string currentTimestamp() const;
    std::string normalizeRelativePath(const std::string& inputPath) const;

public:
    explicit Repository(const std::string& workingDirectory);

    int init();
    int add(const std::string& targetPath);
    int status();
    int commit(const std::string& message);
    int log();
    int rollback(const std::string& hashOrPrefix);
    int show(const std::string& hashOrPrefix);
};

#endif
