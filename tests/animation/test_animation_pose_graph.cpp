#include "scene/animation/animation_pose_graph.h"
#include "scene/3d/skeleton_3d.h"
#include <cassert>
#include <cmath>
static Dictionary node(int id,int type,int a=-1,int b=-1,const char *clip="") {
    Dictionary d; d[Variant("id")]=Variant(id); d[Variant("type")]=Variant(type);
    d[Variant("a")]=Variant(a); d[Variant("b")]=Variant(b); d[Variant("clip")]=Variant(clip); return d;
}
int main() {
    Skeleton3D rig; int bone=rig.add_bone("root");
    assert(rig.add_pose_clip("a",1)); assert(rig.add_pose_clip("b",1));
    assert(rig.insert_pose_key("a",bone,0,Vector3(),Vector3(),Vector3(1,1,1)));
    assert(rig.insert_pose_key("a",bone,1,Vector3(4,0,0),Vector3(),Vector3(1,1,1)));
    assert(rig.insert_pose_key("b",bone,0,Vector3(8,0,0),Vector3(),Vector3(1,1,1)));
    Skeleton3D restored; assert(restored.set_rig_data(rig.get_rig_data()));
    assert(restored.set_authored_clips(rig.get_authored_clips()));
    mex::AnimationPoseGraph graph; Dictionary data; Array nodes;
    nodes.push_back(Variant(node(0,0,-1,-1,"a")));
    nodes.push_back(Variant(node(1,0,-1,-1,"b")));
    nodes.push_back(Variant(node(2,1,0,1)));
    data[Variant("nodes")]=Variant(nodes); data[Variant("output")]=Variant(2);
    assert(graph.set_data(data));
    mex::AnimationPose pose; assert(graph.evaluate(restored,.5,{},pose));
    assert(std::abs(pose.bones[0].position.x-5)<.001f);
    Dictionary cycle=node(3,1,3,0); nodes.push_back(Variant(cycle));
    assert(!graph.set_data(data));
    assert(graph.evaluate(restored,.5,{},pose));
    assert(restored.remove_pose_key("a",bone,1));
    assert(!restored.set_pose_clip_length("b",0));
}
