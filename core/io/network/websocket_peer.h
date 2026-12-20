#pragma once
#include "network_packet.h"
#include <cstdint>
#include <string>
#include <vector>
namespace mex::net {
class WebSocketPeer {
public:
 enum class State { CLOSED, CONNECTING, OPEN, CLOSING };
 bool begin_client_handshake(const std::string &host,const std::string &path,std::string &request,std::string &error);
 bool accept_server_handshake(const std::string &request,std::string &response,std::string &error);
 bool mark_open() noexcept { if(state!=State::CONNECTING)return false;state=State::OPEN;return true; }
 bool encode_frame(const std::vector<std::uint8_t>& payload,std::uint8_t opcode,std::vector<std::uint8_t>&out,bool mask) const;
 bool decode_frame(const std::vector<std::uint8_t>&data,std::vector<std::uint8_t>&payload,std::uint8_t&opcode,std::size_t&consumed) const;
 void close() noexcept { state=State::CLOSED; }
 State get_state() const noexcept { return state; }
private: State state=State::CLOSED;
};
}
