#include "scene/3d/visual_3d.h"

#include <cassert>

int main() {
	MeshInstance3D instance;
	Ref<BoxMesh> near_mesh;
	Ref<BoxMesh> far_mesh;
	near_mesh.instantiate();
	far_mesh.instantiate();
	instance.set_lod_mesh(100.0f, far_mesh);
	instance.set_lod_mesh(40.0f, near_mesh);
	assert(instance.get_lod_count() == 2);
	assert(instance.get_current_lod_index() == -1); // sans caméra, reste sur le maillage source
	Array levels;
	Dictionary far_level;
	far_level[Variant("distance")] = Variant(120.0f);
	far_level[Variant("mesh")] = Variant(far_mesh);
	levels.push_back(Variant(far_level));
	Dictionary near_level;
	near_level[Variant("distance")] = Variant(30.0f);
	near_level[Variant("mesh")] = Variant(near_mesh);
	levels.push_back(Variant(near_level));
	instance.set_lod_levels(levels);
	assert(instance.get_lod_levels().size() == 2);
	instance.clear_lod_meshes();
	assert(instance.get_lod_count() == 0);
	return 0;
}
