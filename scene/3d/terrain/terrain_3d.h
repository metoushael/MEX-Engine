#pragma once
#include "scene/3d/node_3d.h"
#include "scene/3d/terrain/terrain_data.h"
#include "servers/world/visibility_manager.h"
class Terrain3D : public Node3D {
 GDCLASS(Terrain3D,Node3D)
 Ref<TerrainData> terrain_data; int chunk_size=32; real_t lod_near=80,lod_mid=180,lod_far=350; bool generated=false; VisibilityManager visibility_manager;
 void _generate_chunks(); void _update_lod();
protected: void _notification(int what); static void _bind_methods();
public:
 Terrain3D(); void set_terrain_data(const Ref<TerrainData>&v); Ref<TerrainData> get_terrain_data()const{return terrain_data;}
 void set_chunk_size(int v); int get_chunk_size()const{return chunk_size;}
 void regenerate(); int get_chunk_count()const;
};
