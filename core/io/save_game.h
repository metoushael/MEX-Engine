#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>
namespace mex::io {
struct SaveGameInfo { std::uint32_t version=1; std::vector<std::uint8_t> payload; };
// Versioned binary save container. Writes through a temporary file then renames it into place.
class SaveGame final {
public:
    static bool write(const std::filesystem::path &path, const std::vector<std::uint8_t> &payload, std::uint32_t version=1);
    static bool read(const std::filesystem::path &path, SaveGameInfo &out, std::uint64_t max_payload_bytes=256ull*1024ull*1024ull);
};
}
