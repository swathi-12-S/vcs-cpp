#include "CommitList.hpp"

#include <fstream>
#include <sstream>

CommitNode::CommitNode()
    : hash("00000000"),
      message(""),
      timestamp(""),
      fileCount(0),
      totalBytes(0),
      next(nullptr) {}

CommitNode::CommitNode(
    const std::string& hashValue,
    const std::string& commitMessage,
    const std::string& timeStr,
    int files,
    long long bytes
)
    : hash(hashValue),
      message(commitMessage),
      timestamp(timeStr),
      fileCount(files),
      totalBytes(bytes),
      next(nullptr) {}

CommitList::CommitList() : head_(nullptr), tail_(nullptr), size_(0), headRef_("") {}

CommitList::CommitList(const CommitList& other)
    : head_(nullptr), tail_(nullptr), size_(0), headRef_("") {
    copyFrom(other);
}

CommitList& CommitList::operator=(const CommitList& other) {
    if (this != &other) {
        clear();
        copyFrom(other);
    }
    return *this;
}

CommitList::~CommitList() {
    clear();
}

void CommitList::copyFrom(const CommitList& other) {
    headRef_ = other.headRef_;
    const CommitNode* cur = other.head_;
    while (cur != nullptr) {
        append(cur->hash, cur->message, cur->timestamp, cur->fileCount, cur->totalBytes);
        cur = cur->next;
    }
}

void CommitList::append(
    const std::string& hashValue,
    const std::string& message,
    const std::string& timestamp,
    int fileCount,
    long long totalBytes
) {
    CommitNode* node = new CommitNode(hashValue, message, timestamp, fileCount, totalBytes);
    if (tail_ == nullptr) {
        head_ = node;
        tail_ = node;
    } else {
        tail_->next = node;
        tail_ = node;
    }
    ++size_;
}

void CommitList::clear() {
    CommitNode* cur = head_;
    while (cur != nullptr) {
        CommitNode* nextNode = cur->next;
        delete cur;
        cur = nextNode;
    }
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

bool CommitList::empty() const {
    return size_ == 0;
}

std::size_t CommitList::size() const {
    return size_;
}

const CommitNode* CommitList::head() const {
    return head_;
}

const CommitNode* CommitList::tail() const {
    return tail_;
}

const CommitNode* CommitList::findByHash(const std::string& hashOrPrefix) const {
    if (hashOrPrefix.empty()) {
        return nullptr;
    }
    const CommitNode* cur = head_;
    const CommitNode* prefixMatch = nullptr;
    int prefixMatches = 0;

    while (cur != nullptr) {
        if (cur->hash == hashOrPrefix) {
            return cur;
        }
        if (cur->hash.compare(0, hashOrPrefix.size(), hashOrPrefix) == 0) {
            prefixMatch = cur;
            ++prefixMatches;
        }
        cur = cur->next;
    }
    return (prefixMatches == 1) ? prefixMatch : nullptr;
}

bool CommitList::containsHash(const std::string& hashValue) const {
    const CommitNode* cur = head_;
    while (cur != nullptr) {
        if (cur->hash == hashValue) {
            return true;
        }
        cur = cur->next;
    }
    return false;
}

const std::string& CommitList::getHeadRef() const {
    return headRef_;
}

void CommitList::setHeadRef(const std::string& hashValue) {
    headRef_ = hashValue;
}

static std::string sanitizeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        char c = value[i];
        if (c == '\t' || c == '\n' || c == '\r') {
            out.push_back(' ');
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool CommitList::saveToFile(const std::string& filePath) const {
    std::ofstream out(filePath.c_str(), std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out << "HEAD\t" << headRef_ << "\n";
    const CommitNode* cur = head_;
    while (cur != nullptr) {
        out << cur->hash << "\t"
            << cur->timestamp << "\t"
            << cur->fileCount << "\t"
            << cur->totalBytes << "\t"
            << sanitizeField(cur->message) << "\n";
        cur = cur->next;
    }
    return out.good();
}

bool CommitList::loadFromFile(const std::string& filePath) {
    clear();
    headRef_.clear();

    std::ifstream in(filePath.c_str());
    if (!in.is_open()) {
        return false;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        if (line.empty()) {
            continue;
        }
        if (line.compare(0, 5, "HEAD\t") == 0) {
            headRef_ = line.substr(5);
            continue;
        }

        std::stringstream ss(line);
        std::string hashVal;
        std::string timeVal;
        std::string filesStr;
        std::string bytesStr;
        std::string msgVal;

        if (!std::getline(ss, hashVal, '\t')) continue;
        if (!std::getline(ss, timeVal, '\t')) continue;
        if (!std::getline(ss, filesStr, '\t')) continue;
        if (!std::getline(ss, bytesStr, '\t')) continue;
        std::getline(ss, msgVal);

        int fCount = 0;
        long long bCount = 0;
        std::stringstream(filesStr) >> fCount;
        std::stringstream(bytesStr) >> bCount;
        append(hashVal, msgVal, timeVal, fCount, bCount);
    }
    return true;
}
