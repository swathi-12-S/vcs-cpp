#ifndef HASH_UTIL_HPP
#define HASH_UTIL_HPP

#include <string>

class HashUtil {
public:
    // Generates an 8-character hexadecimal hash from commit metadata and content.
    static std::string generateCommitHash(
        const std::string& parentHash,
        const std::string& message,
        const std::string& timestamp,
        const std::string& manifestSummary,
        unsigned int salt = 0
    );
};

#endif
