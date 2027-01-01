#include "scene/animation/animation_player.h"
#include <algorithm>
#include <cmath>
#include <vector>

bool AnimationPlayer::edit_keys(const String &animation,const Dictionary &selection,real_t offset,KeyEdit operation) {
    if (!has_animation(animation) || !std::isfinite(offset)) return false;
    struct Key { float time; Variant value; };
    struct Change { String track; std::vector<Key> keys; };
    std::vector<Change> changes;
    float length=get_animation_length(animation);
    for (const auto &entry:selection.map()) {
        String track=entry.first.as_string(); Array times=entry.second.as_array();
        std::vector<Key> keys,extra; int count=track_get_key_count(animation,track);
        for (int i=0;i<count;++i) {
            float t=track_get_key_time(animation,track,i);
            Variant value=track_get_key_value(animation,track,i); bool selected=false;
            for (const Variant &v:times.vec()) if (std::abs(v.as_float()-t)<.0005) { selected=true; break; }
            if (!selected || operation==KeyEdit::Copy) keys.push_back({t,value});
            if (selected && operation!=KeyEdit::Delete) {
                float moved=t+offset; if (moved<0 || moved>length || !std::isfinite(moved)) return false;
                keys.push_back({moved,value});
            }
        }
        std::sort(keys.begin(),keys.end(),[](const Key &a,const Key &b){return a.time<b.time;});
        for (size_t i=1;i<keys.size();++i) if (keys[i].time-keys[i-1].time<.0005f) return false;
        changes.push_back({track,std::move(keys)});
    }
    for (const auto &change:changes) {
        int count=track_get_key_count(animation,change.track);
        for (int i=count-1;i>=0;--i) track_remove_key(animation,change.track,i);
        for (const auto &key:change.keys) track_insert_key(animation,change.track,key.time,key.value);
    }
    return true;
}
