#pragma once
#include "core/memory/memory_manager.h"
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>

namespace mex::io {
// Type-safe shared resource cache. Keys should be canonical resource paths or stable resource IDs.
template<class Resource> class ResourceCache final {
public:
    using Ptr = std::shared_ptr<Resource>;
    using Entry = std::pair<const std::string, std::weak_ptr<Resource>>;
    using Map = std::unordered_map<std::string, std::weak_ptr<Resource>, std::hash<std::string>, std::equal_to<std::string>, mex::memory::MemoryAllocator<Entry>>;
    Ptr find(const std::string &key) const { std::lock_guard lock(mutex_); auto it=entries_.find(key); return it==entries_.end()?Ptr{}:it->second.lock(); }
    void insert(std::string key, const Ptr &resource) { if(!resource)return; std::lock_guard lock(mutex_); entries_[std::move(key)]=resource; }
    bool erase(const std::string &key) { std::lock_guard lock(mutex_); return entries_.erase(key)!=0; }
    void prune() { std::lock_guard lock(mutex_); for(auto it=entries_.begin();it!=entries_.end();) if(it->second.expired())it=entries_.erase(it);else ++it; }
    void clear() { std::lock_guard lock(mutex_); entries_.clear(); }
    std::size_t size() const { std::lock_guard lock(mutex_); return entries_.size(); }
private:
    mutable std::mutex mutex_;
    Map entries_;
};
}
