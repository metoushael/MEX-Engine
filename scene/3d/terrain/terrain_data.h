#pragma once
#include "core/object/ref_counted.h"
#include "core/math/vector3.h"
#include "core/memory/memory_manager.h"

class TerrainData : public RefCounted {
 GDCLASS(TerrainData, RefCounted)
 int width=2, depth=2; real_t cell_size=1;
 std::vector<real_t,mex::memory::MemoryAllocator<real_t>> heights;
protected: static void _bind_methods();
public:
 Error create(int p_width,int p_depth,real_t p_cell_size=1);
 bool set_height(int x,int z,real_t height); real_t get_height(int x,int z)const;
 real_t sample_height(real_t x,real_t z)const;
 void generate_noise(int seed,real_t amplitude,real_t frequency);
 int get_width()const{return width;} int get_depth()const{return depth;} real_t get_cell_size()const{return cell_size;}
 const std::vector<real_t,mex::memory::MemoryAllocator<real_t>>&get_heights()const{return heights;}
};
