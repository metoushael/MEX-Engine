#include "scene/animation/animation_player.h"
#include <cassert>
#include <cmath>

static Array key(float t, float v, float in, float out) {
    Array a; a.push_back(Variant(t)); a.push_back(Variant(v));
    a.push_back(Variant(in)); a.push_back(Variant(out)); return a;
}
int main() {
    AnimationPlayer player;
    player.add_animation("walk", 1, true);
    player.track_insert_key("walk", ".:position", 0, Variant(Vector3()));
    player.track_insert_key("walk", ".:position", 1, Variant(Vector3(4,0,0)));
    player.set_root_motion_track(".:position");
    Array curve;
    curve.push_back(Variant(key(0,0,0,0)));
    curve.push_back(Variant(key(1,1,0,0)));
    assert(player.set_track_curve("walk", ".:position", curve));
    assert(player.get_track_curve("walk", ".:position").size()==2);
    player.play("walk");
    player.advance(0.25);
    assert(std::fabs(player.consume_root_motion_delta().x - 0.625f)<0.001f);
    assert(player.consume_root_motion_delta().length()<0.001f);
    Array invalid; invalid.push_back(Variant(key(0,0,0,0)));
    assert(!player.set_track_curve("walk", ".:position", invalid));
    player.set_track_easing("walk", ".:position", 0, 0);
    assert(player.get_track_curve("walk", ".:position").size()==0);
}
