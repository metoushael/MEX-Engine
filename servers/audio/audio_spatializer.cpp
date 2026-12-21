#include "servers/audio/audio_spatializer.h"
#include <algorithm>
#include <cmath>

namespace mex {
AudioSpatialParameters AudioSpatializer::calculate(float sx, float sy, float sz,
        float lx, float ly, float lz, float max_distance, float attenuation, float pan_strength) {
    const float dx = sx - lx, dy = sy - ly, dz = sz - lz;
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float safe_max = std::max(max_distance, 0.001f);
    const float ratio = std::clamp(distance / safe_max, 0.0f, 1.0f);
    const float curve = std::max(attenuation, 0.001f);
    AudioSpatialParameters result;
    result.gain = std::pow(1.0f - ratio, curve);
    // Le panoramique utilise l'axe X relatif; la distance 3D reste utilisée pour le gain.
    result.pan = std::clamp(dx / safe_max * std::max(pan_strength, 0.0f), -1.0f, 1.0f);
    return result;
}
} // namespace mex
