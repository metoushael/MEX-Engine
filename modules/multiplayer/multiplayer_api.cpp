#include "multiplayer_api.h"
#include "packet_serializer.h"
namespace mex::multiplayer {
bool MultiplayerAPI::set_peer(std::shared_ptr<MultiplayerPeer>p){if(p&&p->status()==MultiplayerPeer::ConnectionStatus::DISCONNECTED)return false;transport=std::move(p);return true;}
bool MultiplayerAPI::poll(std::string&e){if(!transport){e="No multiplayer peer configured";return false;}return transport->poll(e);}
bool MultiplayerAPI::send_rpc(const std::string&m,std::uint32_t target,const std::vector<std::uint8_t>&payload,std::string&e){if(!transport||transport->status()!=MultiplayerPeer::ConnectionStatus::CONNECTED){e="Multiplayer transport is not connected";return false;}auto*c=rpc.find(m);if(!c||c->mode==RPCMode::DISABLED){e="RPC method is not registered or disabled";return false;}PacketSerializer serializer;std::vector<std::uint8_t> packet;if(!serializer.serialize(1,next_sequence++,payload,packet,e))return false;if(!transport->send(target,packet,c->reliable)){e="Transport rejected RPC packet";return false;}e.clear();return true;}
}
