#include "network_packet.h"
#include <bit>
#include <cstring>
#include <limits>
namespace mex::net {
void PacketWriter::write_u8(uint8_t v){bytes.push_back(v);} void PacketWriter::write_u16(uint16_t v){write_u8(v>>8);write_u8(v);}
void PacketWriter::write_u32(uint32_t v){for(int s=24;s>=0;s-=8)write_u8(static_cast<uint8_t>(v>>s));}
void PacketWriter::write_u64(uint64_t v){for(int s=56;s>=0;s-=8)write_u8(static_cast<uint8_t>(v>>s));}
void PacketWriter::write_float(float v){write_u32(std::bit_cast<uint32_t>(v));}
bool PacketWriter::write_string(const std::string &v,std::size_t max){if(v.size()>max || v.size()>65535)return false;write_u16(static_cast<uint16_t>(v.size()));bytes.insert(bytes.end(),v.begin(),v.end());return true;}
bool PacketReader::read_bytes(uint8_t *out,std::size_t n){if(n>remaining())return false; if(n)std::memcpy(out,bytes.data()+offset,n);offset+=n;return true;}
bool PacketReader::read_u8(uint8_t &v){return read_bytes(&v,1);} bool PacketReader::read_u16(uint16_t &v){uint8_t b[2];if(!read_bytes(b,2))return false;v=(uint16_t(b[0])<<8)|b[1];return true;}
bool PacketReader::read_u32(uint32_t &v){uint8_t b[4];if(!read_bytes(b,4))return false;v=0;for(auto x:b)v=(v<<8)|x;return true;}
bool PacketReader::read_u64(uint64_t &v){uint8_t b[8];if(!read_bytes(b,8))return false;v=0;for(auto x:b)v=(v<<8)|x;return true;}
bool PacketReader::read_float(float &v){uint32_t bits;if(!read_u32(bits))return false;v=std::bit_cast<float>(bits);return true;}
bool PacketReader::read_string(std::string &v,std::size_t max){uint16_t n;if(!read_u16(n)||n>max||n>remaining())return false;if (n == 0) v.clear(); else v.assign(reinterpret_cast<const char*>(bytes.data()+offset),n);offset+=n;return true;}
} // namespace mex::net
