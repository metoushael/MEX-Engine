#pragma once
#include "core/io/network/network_packet.h"
#include <string>
#include <vector>
namespace mex::multiplayer {
class PacketSerializer { public: static constexpr std::uint32_t MAGIC=0x4D455850; static constexpr std::uint16_t VERSION=1; bool serialize(std::uint16_t type,std::uint32_t sequence,const std::vector<std::uint8_t>&payload,std::vector<std::uint8_t>&out,std::string&error)const; bool deserialize(const std::vector<std::uint8_t>&data,std::uint16_t&type,std::uint32_t&sequence,std::vector<std::uint8_t>&payload,std::string&error)const; };
}
