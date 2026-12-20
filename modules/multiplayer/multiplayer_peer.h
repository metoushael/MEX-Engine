#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace mex::multiplayer {
class MultiplayerPeer { public: enum class ConnectionStatus{DISCONNECTED,CONNECTING,CONNECTED}; virtual ~MultiplayerPeer()=default; virtual ConnectionStatus status()const noexcept=0; virtual std::uint32_t unique_id()const noexcept=0; virtual bool send(std::uint32_t peer,const std::vector<std::uint8_t>&data,bool reliable)=0; virtual bool poll(std::string&error)=0; virtual bool receive(std::uint32_t&peer,std::vector<std::uint8_t>&data)=0; virtual void close()noexcept=0; };
}
