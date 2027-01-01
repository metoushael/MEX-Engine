#include "multiplayer_synchronizer.h"
namespace mex::multiplayer {
std::vector<std::uint8_t> MultiplayerSynchronizer::capture_state()const{return capture?capture():std::vector<std::uint8_t>{};}
bool MultiplayerSynchronizer::apply_state(const std::vector<std::uint8_t>&d)const{if(!apply)return false;apply(d);return true;}
}
