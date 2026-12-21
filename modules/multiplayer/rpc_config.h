#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
namespace mex::multiplayer {
enum class RPCMode : std::uint8_t { DISABLED, AUTHORITY, ANY_PEER };
struct RPCMethodConfig { RPCMode mode=RPCMode::AUTHORITY; bool reliable=true; bool call_local=false; std::uint32_t transfer_channel=0; };
class RPCConfig { public: bool register_method(std::string name,RPCMethodConfig config); bool unregister_method(const std::string&name); const RPCMethodConfig* find(const std::string&name)const; bool can_call(const std::string&name,std::uint32_t sender,bool is_authority)const; private: std::unordered_map<std::string,RPCMethodConfig> methods; };
}
