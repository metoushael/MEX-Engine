#include "core/io/resource_cache.h"
#include "core/memory/memory_manager.h"
#include <cassert>
struct R{int value=7;};
int main(){const auto baseline=mex::memory::MemoryManager::stats().bytes_live;{mex::io::ResourceCache<R> c;auto p=std::make_shared<R>();c.insert("res://a",p);assert(c.find("res://a")==p);assert(mex::memory::MemoryManager::stats().bytes_live>baseline);p.reset();c.prune();assert(c.size()==0);}assert(mex::memory::MemoryManager::stats().bytes_live==baseline);}
