#pragma once
#include "scene/resources/gltf_loader.h"
#include "core/variant/variant.h"
#include <istream>

namespace mex {
// BVH uses the channel order declared for each joint. Coordinates are Y-up,
// right-handed; scale converts source units to engine units.
struct BVHMotion {
    std::vector<GLTFData::Bone> bones;
    GLTFData::Clip clip;
    double frame_time = 0;
    size_t frame_count = 0;
};
bool read_bvh(std::istream &input, const String &clip_name, float scale,
        BVHMotion &result, String &error);
// Converts the imported data to the same serialized representation used by Skeleton3D.
void bvh_native_data(const BVHMotion &motion, Array &rig, Dictionary &clips);
}
