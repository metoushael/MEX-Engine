#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
namespace mex::net {
class PacketWriter {
public:
    void write_u8(uint8_t v); void write_u16(uint16_t v); void write_u32(uint32_t v); void write_u64(uint64_t v);
    void write_float(float v); bool write_string(const std::string &v, std::size_t max_length=65535);
    const std::vector<uint8_t> &data() const { return bytes; }
    std::vector<uint8_t> take() { return std::move(bytes); }
private: std::vector<uint8_t> bytes;
};
class PacketReader {
public:
    explicit PacketReader(const std::vector<uint8_t> &data): bytes(data) {}
    bool read_u8(uint8_t &v); bool read_u16(uint16_t &v); bool read_u32(uint32_t &v); bool read_u64(uint64_t &v);
    bool read_float(float &v); bool read_string(std::string &v, std::size_t max_length=65535);
    std::size_t remaining() const { return bytes.size()-offset; }
private: const std::vector<uint8_t> &bytes; std::size_t offset=0; bool read_bytes(uint8_t *out,std::size_t n);
};
} // namespace mex::net
