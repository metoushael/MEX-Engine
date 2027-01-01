#include "rpc_config.h"
namespace mex::multiplayer {
bool RPCConfig::register_method(std::string n,RPCMethodConfig c){if(n.empty())return false;return methods.emplace(std::move(n),c).second;}
bool RPCConfig::unregister_method(const std::string&n){return methods.erase(n)!=0;}
const RPCMethodConfig* RPCConfig::find(const std::string&n)const{auto i=methods.find(n);return i==methods.end()?nullptr:&i->second;}
bool RPCConfig::can_call(const std::string&n,std::uint32_t sender,bool authority)const{if(sender==0)return false;auto*c=find(n);if(!c||c->mode==RPCMode::DISABLED)return false;return c->mode==RPCMode::ANY_PEER||authority;}
}
