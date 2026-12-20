#include "scene/2d/gpu_particles_2d.h"
#include "scene/3d/gpu_particles_3d.h"
#include "scene/3d/terrain/terrain_data.h"
#include "scene/3d/terrain/terrain_lod.h"
#include "scene/3d/visual_3d.h"
#include "servers/world/visibility_manager.h"

#include <cassert>
#include <cmath>

int main() {
    Ref<TerrainData> data;
    data.instantiate();
    assert(data->create(4, 4, 2.0f) == OK);
    assert(data->set_height(1, 1, 10.0f));
    assert(std::fabs(data->get_height(1, 1) - 10.0f) < 0.001f);
    assert(std::fabs(data->sample_height(2.0f, 2.0f) - 10.0f) < 0.001f);
    data->generate_noise(42, 3.0f, 0.1f);
    assert(std::isfinite(data->sample_height(1.0f, 1.0f)));

    const std::vector<real_t> thresholds{50.0f, 100.0f, 200.0f};
    assert(TerrainLOD::select_level(20.0f, thresholds) == 0);
    assert(TerrainLOD::select_level(75.0f, thresholds) == 1);
    assert(TerrainLOD::select_level(250.0f, thresholds) == 3);
    assert(TerrainLOD::grid_step(3) == 8);

    Camera3D camera;
    VisibilityManager visibility;
    assert(visibility.is_visible(AABB(Vector3(-1, -1, -12), Vector3(2, 2, 2)), camera));
    assert(!visibility.is_visible(AABB(Vector3(-1, -1, 12), Vector3(2, 2, 2)), camera));

    GPUParticles2D particles_2d;
    particles_2d.set_amount(128);
    assert(particles_2d.get_amount() == 128);
    GPUParticles3D particles_3d;
    particles_3d.set_amount(512);
    assert(particles_3d.get_amount() == 512);

    return 0;
}
