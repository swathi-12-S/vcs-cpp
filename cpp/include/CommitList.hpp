#ifndef COMMIT_LIST_HPP
#define COMMIT_LIST_HPP

#include <cstddef>
#include <string>

struct CommitNode {
    std::string hash;
    std::string message;
    std::string timestamp;
    int fileCount;
    long long totalBytes;
    CommitNode* next;

    // Constructor overloading: default and parameterized constructors
    CommitNode();
    CommitNode(
        const std::string& hashValue,
        const std::string& commitMessage,
        const std::string& timeStr,
        int files,
        long long bytes
    );
};

class CommitList {
private:
    CommitNode* head_;
    CommitNode* tail_;
    std::size_t size_;
    std::string headRef_;

    void copyFrom(const CommitList& other);

public:
    CommitList();
    CommitList(const CommitList& other);
    CommitList& operator=(const CommitList& other);
    ~CommitList();

    // O(1) tail insertion using maintained tail_ pointer
    void append(
        const std::string& hashValue,
        const std::string& message,
        const std::string& timestamp,
        int fileCount,
        long long totalBytes
    );

    void clear();
    bool empty() const;
    std::size_t size() const;

    const CommitNode* head() const;
    const CommitNode* tail() const;
    const CommitNode* findByHash(const std::string& hashOrPrefix) const;
    bool containsHash(const std::string& hashValue) const;

    const std::string& getHeadRef() const;
    void setHeadRef(const std::string& hashValue);

    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);
};

#endif
