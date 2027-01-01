#include "scene/audio/audio_studio_project.h"
#include "scene/audio/audio_stream_player.h"
#include <algorithm>
#include <cmath>

namespace {
double number(const Dictionary &d,const char *key,double fallback) {
    return d.get(Variant(key),Variant(fallback)).as_float();
}
bool finite_number(double x) { return std::isfinite(x); }
void apply_bus_configuration(const Array &buses,AudioServer &server) {
    for (const Variant &v:buses.vec()) {
        Dictionary b=v.as_dictionary(); String name=b.get(Variant("name"),Variant(String())).as_string();
        if (name.empty()) continue;
        int i=server.get_bus_index(name);
        if (i<0) { server.add_bus(name); i=server.get_bus_index(name); }
        if (i<0) continue;
        if (i>0) {
            String send=b.get(Variant("send"),Variant("Master")).as_string();
            int dest=server.get_bus_index(send);
            if (dest>=0 && dest<i) server.set_bus_send(i,send);
        }
        server.set_bus_volume_db(i,(float)number(b,"volume_db",0));
        server.set_bus_mute(i,b.get(Variant("mute"),Variant(false)).as_bool());
        server.set_bus_solo(i,b.get(Variant("solo"),Variant(false)).as_bool());
        server.set_bus_bypass_effects(i,b.get(Variant("bypass"),Variant(false)).as_bool());
        if (!b.has(Variant("effects"))) continue;
        Array effects=b.get(Variant("effects"),Variant(Array())).as_array();
        for (int e=server.get_bus_effect_count(i)-1;e>=0;--e) server.remove_bus_effect(i,e);
        for (const Variant &item:effects.vec()) {
            Dictionary d=item.as_dictionary();
            auto *effect=Object::cast_to<AudioEffect>(d.get(Variant("effect"),Variant()).as_object());
            if (!effect) continue;
            Ref<Resource> copy=effect->duplicate();
            Ref<AudioEffect> typed=Object::cast_to<AudioEffect>(copy.ptr());
            if (!typed.is_valid()) continue;
            server.add_bus_effect(i,typed);
            server.set_bus_effect_enabled(i,server.get_bus_effect_count(i)-1,d.get(Variant("enabled"),Variant(true)).as_bool());
        }
    }
}
}
bool AudioStudioProject::set_tracks(const Array &data) {
    for (const Variant &v:data.vec()) {
        Dictionary t=v.as_dictionary();
        if (!finite_number(number(t,"volume_db",0)) || !finite_number(number(t,"pan",0))) return false;
        Array clips=t.get(Variant("clips"),Variant(Array())).as_array();
        for (const Variant &c:clips.vec()) {
            Dictionary clip=c.as_dictionary();
            double start=number(clip,"start",0), offset=number(clip,"offset",0), length=number(clip,"length",0);
            if (clip.get(Variant("path"),Variant(String())).as_string().empty() ||
                !finite_number(start)||!finite_number(offset)||!finite_number(length)||start<0||offset<0||length<=0) return false;
        }
        for (const char *key:{"volume_curve","pan_curve"}) {
            Array curve=t.get(Variant(key),Variant(Array())).as_array();
            double last=-1;
            for (const Variant &p:curve.vec()) {
                Vector2 xy=p.as_vector2();
                if (!finite_number(xy.x)||!finite_number(xy.y)||xy.x<0||xy.x<=last) return false;
                last=xy.x;
            }
        }
    }
    tracks=data.duplicate(); emit_changed(); return true;
}
float AudioStudioProject::automation_value(const Array &points,double time,float fallback) {
    if (!points.size()) return fallback;
    Vector2 a=points[0].as_vector2();
    if (time<=a.x) return a.y;
    for (int i=1;i<points.size();++i) {
        Vector2 b=points[i].as_vector2();
        if (time<=b.x) return a.y+(b.y-a.y)*(float)((time-a.x)/std::max(1e-9,(double)b.x-a.x));
        a=b;
    }
    return a.y;
}
bool AudioStudioProject::capture_snapshot(const String &name,AudioServer &server) {
    if (name.empty()) return false;
    Array buses;
    for (int i=0;i<server.get_bus_count();++i) {
        if (server.get_bus_name(i).find("__MEX_Zone_")==0) continue;
          Dictionary b; b[Variant("name")]=Variant(server.get_bus_name(i));
        b[Variant("volume_db")]=Variant(server.get_bus_volume_db(i));
        b[Variant("mute")]=Variant(server.is_bus_mute(i)); b[Variant("solo")]=Variant(server.is_bus_solo(i));
        b[Variant("send")]=Variant(server.get_bus_send(i));
        b[Variant("bypass")]=Variant(server.is_bus_bypassing_effects(i));
        Array effects;
        for (int e=0;e<server.get_bus_effect_count(i);++e) {
            Ref<AudioEffect> effect=server.get_bus_effect(i,e);
            if (!effect.is_valid()) continue;
            Dictionary entry; entry[Variant("effect")]=Variant(effect->duplicate());
            entry[Variant("enabled")]=Variant(server.is_bus_effect_enabled(i,e)); effects.push_back(Variant(entry));
        }
        b[Variant("effects")]=Variant(effects);
        buses.push_back(Variant(b));
    }
    snapshots[Variant(name)]=Variant(buses); emit_changed(); return true;
}
bool AudioStudioProject::apply_snapshot(const String &name,AudioServer &server,float blend) {
    if (!snapshots.has(Variant(name)) || !std::isfinite(blend)) return false;
    blend=std::clamp(blend,0.f,1.f);
    Array buses=snapshots.get(Variant(name),Variant(Array())).as_array();
    if (blend>=1) { apply_bus_configuration(buses,server); return true; }
    for (const Variant &v:buses.vec()) {
        Dictionary b=v.as_dictionary(); int i=server.get_bus_index(b.get(Variant("name"),Variant(String())).as_string());
        if (i<0) continue;
        float target=(float)number(b,"volume_db",0);
        if (!std::isfinite(target)) continue;
        float current=server.get_bus_volume_db(i);
        server.set_bus_volume_db(i,current+(target-current)*blend);
        if (blend>=1) {
            server.set_bus_mute(i,b.get(Variant("mute"),Variant(false)).as_bool());
            server.set_bus_solo(i,b.get(Variant("solo"),Variant(false)).as_bool());
        }
    }
    return true;
}
void AudioStudioProject::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_tracks","data"),&AudioStudioProject::set_tracks);
    ClassDB::bind_method(D_METHOD("get_tracks"),&AudioStudioProject::get_tracks);
    ClassDB::bind_method(D_METHOD("set_snapshots","data"),&AudioStudioProject::set_snapshots);
    ClassDB::bind_method(D_METHOD("get_snapshots"),&AudioStudioProject::get_snapshots);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY,"tracks",PROPERTY_HINT_NONE,"",PROPERTY_USAGE_NO_EDITOR),"set_tracks","get_tracks");
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY,"snapshots",PROPERTY_HINT_NONE,"",PROPERTY_USAGE_NO_EDITOR),"set_snapshots","get_snapshots");
}
void AudioStudioTransport::stop(AudioServer &server,bool rewind) {
    for (const Voice &v:voices) server.stop(v.id);
    voices.clear(); playing=false; if (rewind) position=0;
}
void AudioStudioTransport::seek(AudioServer &server,double time) {
    bool resume=playing; stop(server,false);
    position=std::isfinite(time)?std::max(0.0,time):0; playing=resume;
}
void AudioStudioTransport::update(AudioStudioProject &project,AudioServer &server,double delta) {
    if (!playing || !std::isfinite(delta) || delta<0) return;
    Array tracks=project.get_tracks();
    bool solo=false; double end=0;
    for (const Variant &v:tracks.vec()) if (v.as_dictionary().get(Variant("solo"),Variant(false)).as_bool()) solo=true;
    std::vector<Voice> active;
    for (int t=0;t<tracks.size();++t) {
        Dictionary track=tracks[t].as_dictionary();
        bool muted=track.get(Variant("mute"),Variant(false)).as_bool() ||
            (solo && !track.get(Variant("solo"),Variant(false)).as_bool());
        float volume=AudioStudioProject::automation_value(track.get(Variant("volume_curve"),Variant(Array())).as_array(),position,(float)number(track,"volume_db",0));
        float pan=AudioStudioProject::automation_value(track.get(Variant("pan_curve"),Variant(Array())).as_array(),position,(float)number(track,"pan",0));
        float gain=muted?0.f:std::pow(10.f,std::clamp(volume,-80.f,24.f)/20.f);
        Array clips=track.get(Variant("clips"),Variant(Array())).as_array();
        for (int c=0;c<clips.size();++c) {
            Dictionary clip=clips[c].as_dictionary();
            double start=number(clip,"start",0), length=number(clip,"length",0);
            end=std::max(end,start+length);
            if (position<start || position>=start+length) continue;
            Voice voice{t,c,0,start+length};
            for (const Voice &v:voices) if (v.track==t && v.clip==c) { voice=v; break; }
            if (!voice.id) {
                String path=clip.get(Variant("path"),Variant(String())).as_string();
                int bus=std::max(server.get_bus_index(track.get(Variant("bus"),Variant("Master")).as_string()),0);
                double from=number(clip,"offset",0)+position-start;
                if (clip.get(Variant("disk"),Variant(false)).as_bool()) {
                    voice.id=server.play_disk(path,gain,false,from,bus);
                } else {
                    Ref<Resource> resource=ResourceLoader::load(path);
                    Ref<AudioStream> stream=Object::cast_to<AudioStream>(resource.ptr());
                    if (stream.is_valid()) voice.id=stream->play_on(server,gain,false,from,bus,1);
                }
            }
            if (voice.id) {
                server.set_voice_volume(voice.id,gain); server.set_voice_pan(voice.id,std::clamp(pan,-1.f,1.f));
                active.push_back(voice);
            }
        }
    }
    for (const Voice &old:voices) {
        bool found=false; for (const Voice &v:active) if (v.id==old.id) { found=true; break; }
        if (!found) server.stop(old.id);
    }
    voices=std::move(active); position+=delta;
    if (position>=end) {
        if (loop && end>0) seek(server,std::fmod(position,end));
        else stop(server,false);
    }
}
bool AudioSnapshotTransition::start(const AudioStudioProject &project,const String &name,AudioServer &server,double seconds) {
    Dictionary snapshots=project.get_snapshots();
    if (!snapshots.has(Variant(name)) || !std::isfinite(seconds) || seconds<0) return false;
    Array data=snapshots.get(Variant(name),Variant(Array())).as_array();
    configuration=data.duplicate();
    std::vector<BusTarget> next;
    for (const Variant &v:data.vec()) {
        Dictionary b=v.as_dictionary(); String bus=b.get(Variant("name"),Variant(String())).as_string();
        int index=server.get_bus_index(bus); float target=(float)number(b,"volume_db",0);
        if (index<0 || !std::isfinite(target)) continue;
        next.push_back({bus,server.get_bus_volume_db(index),target,
            b.get(Variant("mute"),Variant(false)).as_bool(),b.get(Variant("solo"),Variant(false)).as_bool()});
    }
    buses=std::move(next); elapsed=0; duration=seconds;
    if (duration==0) update(server,0);
    return !buses.empty() || data.size()>0;
}
void AudioSnapshotTransition::update(AudioServer &server,double delta) {
    if (buses.empty() || !std::isfinite(delta) || delta<0) return;
    elapsed+=delta; float t=duration>0?(float)std::min(1.0,elapsed/duration):1.f;
    for (const auto &b:buses) {
        int i=server.get_bus_index(b.name); if (i<0) continue;
        server.set_bus_volume_db(i,b.from+(b.to-b.from)*t);
        if (t>=1) { server.set_bus_mute(i,b.mute); server.set_bus_solo(i,b.solo); }
    }
    if (t>=1) { apply_bus_configuration(configuration,server); buses.clear(); configuration=Array(); }
}

