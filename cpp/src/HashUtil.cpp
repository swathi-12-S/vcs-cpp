#include "HashUtil.hpp"

#include <cstdint>
#include <iomanip>
#include <sstream>

static std::uint64_t fnv1a64(const std::string& input, std::uint64_t seed) {
    const std::uint64_t prime = 1099511628211ULL;
    std::uint64_t hash = seed;
    for (std::size_t i = 0; i < input.size(); ++i) {
        hash ^= static_cast<unsigned char>(input[i]);
        hash *= prime;
    }
    return hash;
}

std::string HashUtil::generateCommitHash(
    const std::string& parentHash,
    const std::string& message,
    const std::string& timestamp,
    const std::string& manifestSummary,
    unsigned int salt
) {
    std::ostringstream payload;
    payload << parentHash << "|" << timestamp << "|" << message << "|" << manifestSummary << "|" << salt;

    std::uint64_t h = fnv1a64(payload.str(), 14695981039346656037ULL);
    // Avalanche mix to fold high and low bits into a uniform 32-bit digest
    h ^= (h >> 33);
    h *= 0xff51afd7ed558ccdULL;
    h ^= (h >> 33);
    h *= 0xc4ceb9fe1a85ec53ULL;
    h ^= (h >> 33);

    std::uint32_t digest32 = static_cast<std::uint32_t>(h ^ (h >> 32));
    std::ostringstream hexOut;
    hexOut << std::hex << std::nouppercase << std::setw(8) << std::setfill('0') << digest32;
    return hexOut.str();
}
