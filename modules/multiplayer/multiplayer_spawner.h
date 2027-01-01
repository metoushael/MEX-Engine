#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
namespace mex::multiplayer {
class MultiplayerSpawner { public: using SpawnCallback=std::function<void(std::uint64_t,const std::string&)>; void set_callback(SpawnCallback cb){callback=std::move(cb);} bool register_spawnable(std::string key); bool spawn(std::uint64_t network_id,const std::string&key); bool despawn(std::uint64_t network_id); bool contains(std::uint64_t id)const{return spawned.count(id)!=0;} private: std::unordered_map<std::string,bool> spawnables; std::unordered_map<std::uint64_t,std::string> spawned; SpawnCallback callback; };
}
