#include "scene/3d/audio_zone_3d.h"
#include "scene/main/scene_tree.h"
#include "servers/audio_server.h"
#include "core/string/ustring.h"
#include <algorithm>
#include <cmath>
std::vector<ObjectID> AudioZone3D::zones;
void AudioZone3D::_notification(int what) {
    if (what==NOTIFICATION_ENTER_TREE) zones.push_back(get_instance_id());
    if (what==NOTIFICATION_EXIT_TREE) {
        zones.erase(std::remove(zones.begin(),zones.end(),get_instance_id()),zones.end());
        if (auto *s=AudioServer::get_singleton()) {
            int bus=s->get_bus_index(bus_name); if (!bus_name.empty() && bus>0) s->remove_bus(bus);
        }
        bus_name.clear(); reverb.unref();
    }
}
void AudioZone3D::set_room(float v) { room=std::clamp(v,0.f,1.f); if (reverb.is_valid()) reverb->set_room_size(room); }
void AudioZone3D::set_damping(float v) { damping=std::clamp(v,0.f,1.f); if (reverb.is_valid()) reverb->set_damping(damping); }
float AudioZone3D::influence(const Vector3 &world) const {
    if (!enabled) return 0;
    Vector3 p=to_local(world);
    float edge=sphere?radius-p.length():std::min({half_extents.x-std::abs(p.x),half_extents.y-std::abs(p.y),half_extents.z-std::abs(p.z)});
    if (edge<0) return 0;
    return std::clamp(wet,0.f,1.f)*(fade>0?std::clamp(edge/fade,0.f,1.f):1.f);
}
AudioZone3D *AudioZone3D::find_at(const Node *context,const Vector3 &point,float &amount) {
    amount=0; AudioZone3D *best=nullptr;
    for (ObjectID id:zones) {
        auto *zone=Object::cast_to<AudioZone3D>(ObjectDB::get_instance(id));
        if (!zone || !context || zone->get_tree()!=context->get_tree()) continue;
        float a=zone->influence(point);
        if (a>0 && (!best || zone->priority>best->priority || (zone->priority==best->priority && a>amount))) {
            best=zone; amount=a;
        }
    }
    return best;
}
int AudioZone3D::ensure_bus() {
    auto *server=AudioServer::get_singleton(); if (!server) return -1;
    if (!bus_name.empty()) { int i=server->get_bus_index(bus_name); if (i>=0) return i; }
    bus_name="__MEX_Zone_"+itos((int64_t)get_instance_id());
    server->add_bus(bus_name); int i=server->get_bus_index(bus_name);
    if (i<=0) return -1;
    reverb.instantiate(); reverb->set_room_size(room); reverb->set_damping(damping);
    reverb->set_dry(0); reverb->set_wet(1); server->add_bus_effect(i,reverb);
    return i;
}
#define ZONE_PROP(type,key,set,get) \
    ClassDB::bind_method(D_METHOD(#set,"value"),&AudioZone3D::set); \
    ClassDB::bind_method(D_METHOD(#get),&AudioZone3D::get); \
    ADD_PROPERTY(PropertyInfo(Variant::type,key),#set,#get)
void AudioZone3D::_bind_methods() {
    ZONE_PROP(VECTOR3,"half_extents",set_half_extents,get_half_extents);
    ZONE_PROP(FLOAT,"radius",set_radius,get_radius);
    ZONE_PROP(FLOAT,"fade",set_fade,get_fade);
    ZONE_PROP(FLOAT,"wet",set_wet,get_wet);
    ZONE_PROP(FLOAT,"room",set_room,get_room);
    ZONE_PROP(FLOAT,"damping",set_damping,get_damping);
    ZONE_PROP(INT,"priority",set_priority,get_priority);
    ZONE_PROP(BOOL,"sphere",set_sphere,is_sphere);
    ZONE_PROP(BOOL,"enabled",set_enabled,is_enabled);
}


