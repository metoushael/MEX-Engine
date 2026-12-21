#pragma once
#include "multiplayer_peer.h"
#include "rpc_config.h"
#include <memory>
#include <string>
#include <vector>
namespace mex::multiplayer {
class MultiplayerAPI { public: bool set_peer(std::shared_ptr<MultiplayerPeer> peer); std::shared_ptr<MultiplayerPeer> get_peer()const{return transport;} bool poll(std::string&error); bool send_rpc(const std::string&method,std::uint32_t target,const std::vector<std::uint8_t>&payload,std::string&error); bool register_rpc(const std::string&name,RPCMethodConfig config){return rpc.register_method(name,config);} private: std::shared_ptr<MultiplayerPeer> transport; RPCConfig rpc; std::uint32_t next_sequence=1; };
}
