#pragma once
#include "core/io/resource.h"
#include "core/variant/variant.h"
#include <vector>

class AudioServer;
// Editable arrangement. Clips reference regular AudioStream resources by path.
class AudioStudioProject : public Resource {
    GDCLASS(AudioStudioProject, Resource)
    Array tracks;
    Dictionary snapshots;
protected:
    static void _bind_methods();
public:
    Array get_tracks() const { return tracks.duplicate(); }
    bool set_tracks(const Array &data);
    Dictionary get_snapshots() const { return snapshots.duplicate(); }
    void set_snapshots(const Dictionary &data) { snapshots=data.duplicate(); }
    bool capture_snapshot(const String &name,AudioServer &server);
    bool apply_snapshot(const String &name,AudioServer &server,float blend=1);
    static float automation_value(const Array &points,double time,float fallback);
};

// Main-thread transport. It submits actual streams to AudioServer.
class AudioStudioTransport {
    struct Voice { int track,clip,id; double end; };
    std::vector<Voice> voices;
    bool playing=false, loop=false;
    double position=0;
public:
    void play() { playing=true; }
    void stop(AudioServer &server,bool rewind=true);
    void seek(AudioServer &server,double time);
    void set_loop(bool value) { loop=value; }
    bool is_playing() const { return playing; }
    double get_position() const { return position; }
    void update(AudioStudioProject &project,AudioServer &server,double delta);
};

class AudioSnapshotTransition {
    struct BusTarget { String name; float from,to; bool mute,solo; };
    std::vector<BusTarget> buses;
    double elapsed=0,duration=0;
    Array configuration;
public:
    bool start(const AudioStudioProject &project,const String &name,AudioServer &server,double seconds);
    void update(AudioServer &server,double delta);
};
