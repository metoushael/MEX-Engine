#include "scene/animation/physical_animation_controller.h"
#include "scene/animation/animation_tree.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/3d/skeleton_retargeter_3d.h"
#include <cassert>
#include <limits>
int main() {
    PhysicalAnimationController controller;
    controller.set_physical_weight(2);
    assert(controller.get_physical_weight()==1);
    controller.set_stiffness(25);
    controller.set_stiffness(-1);
    assert(controller.get_stiffness()==25);
    controller.set_damping(std::numeric_limits<float>::infinity());
    assert(controller.get_damping()==12);
    AnimationTree tree;
    assert(tree.add_state("idle"));
    Dictionary layout; layout[Variant("idle")]=Variant(Vector2(12,34));
    tree.set_graph_layout(layout);
    assert(tree.get_graph_layout().get(Variant("idle"),Variant(Vector2())).as_vector2().x==12);
    SkeletonRetargeter3D retarget;
    Dictionary mapping; mapping[Variant("arm")]=Variant("upper_arm");
    retarget.set_bone_mappings(mapping);
    assert(retarget.get_bone_mappings().get(Variant("arm"),Variant(String())).as_string()==String("upper_arm"));
    Skeleton3D skeleton;
    int root=skeleton.add_bone("root");
    assert(root>=0);
    auto pose=skeleton.capture_pose();
    skeleton.set_bone_pose_position(root,Vector3(1,2,3));
    assert(skeleton.apply_pose(pose));
    assert(skeleton.get_bone_pose_position(root).length()<0.001f);
}
