#include "scene/audio/audio_studio_project.h"
#include "servers/audio_server.h"
#include <cassert>
#include <cmath>
int main() {
    Array curve;
    curve.push_back(Variant(Vector2(0,0))); curve.push_back(Variant(Vector2(2,-12)));
    assert(std::abs(AudioStudioProject::automation_value(curve,1,0)+6)<.001f);
    AudioStudioProject project;
    Dictionary track; track[Variant("volume_db")]=Variant(0);
    track[Variant("volume_curve")]=Variant(curve);
    Array tracks; tracks.push_back(Variant(track)); assert(project.set_tracks(tracks));
    AudioServer server; server.add_bus("Music"); server.set_bus_volume_db(1,-8);
    assert(project.capture_snapshot("Game",server));
    server.set_bus_volume_db(1,0);
    assert(project.apply_snapshot("Game",server));
    assert(std::abs(server.get_bus_volume_db(1)+8)<.001f);
    AudioEffectCompressor compressor; AudioEffectNoiseGate gate; AudioEffectEQ3 eq;
    AudioEffect::State cs,gs,es;
    float signal[2048]; for (float &x:signal) x=.8f;
    compressor.process(cs,signal,1024,44100);
    assert(std::abs(signal[2046])<.8f);
    gate.process(gs,signal,1024,44100);
    eq.process(es,signal,1024,44100);
    for (float x:signal) assert(std::isfinite(x));
}
