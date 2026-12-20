#pragma once
#include "scene/3d/node_3d.h"
#include "scene/3d/terrain/terrain_data.h"
class TerrainChunk : public Node3D {
 GDCLASS(TerrainChunk,Node3D)
 RID mesh,instance; Ref<TerrainData> data; int start_x=0,start_z=0,quads=32,lod=0; real_t spacing=1;
 void _rebuild();
protected: void _notification(int what); static void _bind_methods();
public:
 void configure(const Ref<TerrainData>&p_data,int x,int z,int p_quads,int p_lod=0);
 void set_lod(int v); int get_lod()const{return lod;} RID get_mesh_rid()const{return mesh;}
 ~TerrainChunk();
};
