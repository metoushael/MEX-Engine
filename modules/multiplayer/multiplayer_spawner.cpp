#include "multiplayer_spawner.h"
namespace mex::multiplayer {
bool MultiplayerSpawner::register_spawnable(std::string k){if(k.empty())return false;return spawnables.emplace(std::move(k),true).second;}
bool MultiplayerSpawner::spawn(std::uint64_t id,const std::string&k){if(!id||!spawnables.count(k)||spawned.count(id))return false;spawned.emplace(id,k);if(callback)callback(id,k);return true;}
bool MultiplayerSpawner::despawn(std::uint64_t id){return spawned.erase(id)!=0;}
}
