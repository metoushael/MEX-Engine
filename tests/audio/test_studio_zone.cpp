#include "scene/3d/audio_zone_3d.h"
#include "servers/audio/wav_disk_stream.h"
#include "servers/audio_effects.h"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>

int main() {
    AudioZone3D zone;
    zone.set_radius(5); zone.set_sphere(true); zone.set_fade(1); zone.set_wet(.5f);
    assert(std::abs(zone.influence(Vector3(0,0,0))-.5f)<.001f);
    assert(zone.influence(Vector3(6,0,0))==0);
    zone.set_enabled(false); assert(zone.influence(Vector3())==0);
    AudioEffectStereoWidth width; width.set_width(0);
    AudioEffect::State state; float stereo[2]={1,-1};
    width.process(state,stereo,1,44100); assert(std::abs(stereo[0])+std::abs(stereo[1])<.001f);
    return 0;
}

