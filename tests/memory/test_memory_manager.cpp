#include "core/memory/memory_manager.h"
#include "core/memory/arena_allocator.h"
#include "core/memory/pool_allocator.h"
#include <cassert>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <utility>
#include <thread>
int main(){
 auto before=mex::memory::MemoryManager::stats(); void *p=mex::memory::MemoryManager::allocate(128,64);
 assert(reinterpret_cast<std::uintptr_t>(p)%64==0); auto during=mex::memory::MemoryManager::stats(); assert(during.bytes_live>=before.bytes_live+128);
 mex::memory::MemoryManager::deallocate(p,64); auto after=mex::memory::MemoryManager::stats(); assert(after.bytes_live==before.bytes_live);
 mex::memory::ArenaAllocator arena(256); auto *a=arena.allocate(32,16); assert(reinterpret_cast<std::uintptr_t>(a)%16==0); arena.reset(); assert(arena.used()==0);
 mex::memory::ArenaAllocator moved_arena(std::move(arena));assert(arena.capacity()==0&&moved_arena.capacity()==256);
 auto arena_stats=mex::memory::MemoryManager::stats();
 { mex::memory::ArenaAllocator tracked_arena(128); auto after_arena=mex::memory::MemoryManager::stats(); assert(after_arena.bytes_live>=arena_stats.bytes_live+128); }
 assert(mex::memory::MemoryManager::stats().bytes_live==arena_stats.bytes_live);
 const auto pool_metadata_baseline=mex::memory::MemoryManager::stats().bytes_live;
 { mex::memory::PoolAllocator tracked_pool(16,4,16);assert(mex::memory::MemoryManager::stats().bytes_live>pool_metadata_baseline); }
 assert(mex::memory::MemoryManager::stats().bytes_live==pool_metadata_baseline);
 mex::memory::PoolAllocator pool(24,2,32);
 void *first=pool.allocate(),*second=pool.allocate();
 assert(first&&second&&first!=second);
 assert(reinterpret_cast<std::uintptr_t>(first)%32==0&&pool.in_use()==2&&pool.available()==0);
 assert(pool.allocate()==nullptr);
 assert(pool.deallocate(first)&&!pool.deallocate(first));
 int foreign=0; assert(!pool.deallocate(&foreign));
 assert(pool.deallocate(second)&&pool.available()==2);
 pool.reset();assert(pool.in_use()==0&&pool.available()==pool.capacity());
 const auto allocator_baseline=mex::memory::MemoryManager::stats().bytes_live;
 { std::vector<int,mex::memory::MemoryAllocator<int>> tracked_values;tracked_values.resize(64);tracked_values[0]=23;assert(tracked_values[0]==23);assert(mex::memory::MemoryManager::stats().bytes_live>allocator_baseline); }
 assert(mex::memory::MemoryManager::stats().bytes_live==allocator_baseline);
 bool invalid_alignment=false;try{mex::memory::PoolAllocator invalid_pool(8,1,3);}catch(const std::invalid_argument&){invalid_alignment=true;}assert(invalid_alignment);
 bool invalid_memory_alignment=false;try{(void)mex::memory::MemoryManager::allocate(8,3);}catch(const std::invalid_argument&){invalid_memory_alignment=true;}assert(invalid_memory_alignment);
 bool oversized_alignment=false;try{(void)mex::memory::MemoryManager::allocate(8,(std::size_t(1)<<(sizeof(std::size_t)*8-1)));}catch(const std::bad_alloc&){oversized_alignment=true;}assert(oversized_alignment);
 std::vector<std::thread> workers;
 for(int worker=0;worker<4;++worker)workers.emplace_back([](){for(int i=0;i<200;++i){void *block=mex::memory::MemoryManager::allocate(48,64);assert(reinterpret_cast<std::uintptr_t>(block)%64==0);mex::memory::MemoryManager::deallocate(block,64);}});
 for(auto &worker:workers)worker.join();
 assert(mex::memory::MemoryManager::stats().bytes_live==allocator_baseline);
}
