#pragma once

namespace mex {
struct AudioSpatialParameters {
    float gain = 1.0f;
    float pan = 0.0f;
};

// Calcul de spatialisation panoramique/atténuation réutilisable par les lecteurs 2D/3D.
class AudioSpatializer {
public:
    static AudioSpatialParameters calculate(float source_x, float source_y, float source_z,
            float listener_x, float listener_y, float listener_z,
            float max_distance, float attenuation = 1.0f, float pan_strength = 1.0f);
};
} // namespace mex
