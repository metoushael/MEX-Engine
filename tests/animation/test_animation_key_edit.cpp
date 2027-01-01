#include "scene/animation/animation_player.h"
#include "scene/animation/animation_pose_graph.h"
#include <cassert>

int main() {
    AnimationPlayer player;
    player.add_animation("walk",2.f,true);
    player.track_insert_key("walk","Body:position",0.f,Variant(Vector3()));
    player.track_insert_key("walk","Body:position",1.f,Variant(Vector3(1,0,0)));
    Dictionary selection; Array times; times.push_back(Variant(0.f));
    selection[Variant("Body:position")]=Variant(times);
    assert(!player.edit_keys("walk",selection,1.f,AnimationPlayer::KeyEdit::Move));
    assert(player.track_get_key_count("walk","Body:position")==2);
    assert(player.edit_keys("walk",selection,.5f,AnimationPlayer::KeyEdit::Copy));
    assert(player.track_get_key_count("walk","Body:position")==3);
    assert(player.edit_keys("walk",selection,.5f,AnimationPlayer::KeyEdit::Delete));
    assert(player.track_get_key_count("walk","Body:position")==2);
    mex::AnimationPoseGraph graph;
    Array nodes; Dictionary a,b,data;
    a[Variant("id")]=Variant(0); a[Variant("type")]=Variant(0);
    b[Variant("id")]=Variant(1); b[Variant("type")]=Variant(3); b[Variant("a")]=Variant(0);
    nodes.push_back(Variant(a)); nodes.push_back(Variant(b));
    data[Variant("nodes")]=Variant(nodes); data[Variant("output")]=Variant(1);
    assert(graph.set_data(data));
    b[Variant("a")]=Variant(1); nodes[1]=Variant(b); data[Variant("nodes")]=Variant(nodes);
    assert(!graph.set_data(data));
    return 0;
}
