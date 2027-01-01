#include "scene/animation/animation_curve.h"
#include "scene/main/scene_tree.h"
#include "scene/3d/node_3d.h"
#include "scene/3d/visual_3d.h"
// Dock « Animation » : édition des animations d'un AnimatedSprite2D (plages d'images) et
// d'un AnimationPlayer (pistes de propriétés et images clés), avec aperçu dans la vue 2D.
#include "editor_node.h"

#include "core/string/ustring.h"
#include "scene/2d/animated_sprite_2d.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/animation/animation_player.h"
#include "scene/animation/animation_tree.h"
#include "scene/main/node.h"

#include "editor_ui.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <cmath>

namespace {

void _collect_paths(Node *p_base, Node *p_node, std::vector<String> &r_paths) {
	r_paths.push_back(p_node == p_base ? String(".") : p_base->get_path_to(p_node));
	for (Node *child : p_node->get_children_vector()) {
		_collect_paths(p_base, child, r_paths);
	}
}

// Propriétés qu'une piste peut animer.
bool _is_animatable(const PropertyInfo &p_info) {
	if (p_info.usage & (PROPERTY_USAGE_CATEGORY | PROPERTY_USAGE_GROUP)) {
		return false;
	}
	switch (p_info.type) {
		case Variant::BOOL:
		case Variant::INT:
		case Variant::FLOAT:
		case Variant::VECTOR2:
		case Variant::VECTOR3:
		case Variant::COLOR:
		case Variant::STRING:
			return p_info.name != "name" && p_info.name != "anchors_preset";
		default:
			return false;
	}
}

String _unique_name(const Dictionary &p_dict, const String &p_base) {
	if (!p_dict.has(Variant(p_base))) {
		return p_base;
	}
	for (int i = 2;; i++) {
		const String name = p_base + itos(i);
		if (!p_dict.has(Variant(name))) {
			return name;
		}
	}
}

} // namespace

// ---------------------------------------------------------------------------
// Aperçu : les valeurs d'origine des propriétés animées sont mises de côté, puis
// restaurées à la fin de l'aperçu. Elles ne sont jamais enregistrées dans la scène.
// ---------------------------------------------------------------------------
void EditorNode::_anim_backup_property(Object *p_object, const String &p_property) {
	const ObjectID id = p_object->get_instance_id();
	for (const AnimBackup &backup : anim_backup) {
		if (backup.id == id && backup.property == p_property) {
			return;
		}
	}
	bool valid = false;
	const Variant value = p_object->get(p_property, &valid);
	if (valid) {
		anim_backup.push_back({ id, p_property, value });
	}
}

void EditorNode::_anim_swap_backup() const {
	for (AnimBackup &backup : anim_backup) {
		Object *object = ObjectDB::get_instance(backup.id);
		if (!object) {
			continue;
		}
		const Variant current = object->get(backup.property);
		object->set(backup.property, backup.value);
		backup.value = current;
	}
}

void EditorNode::_anim_end_preview() {
    imu_live=false; imu_provider.stop();
    motion_recorder.stop();
    motion_retarget_preview=false;
    anim_preview_dirty = true;
    anim_graph_playing = false;
	anim_playing = false;
	if (AnimatedSprite2D *sprite = Object::cast_to<AnimatedSprite2D>(ObjectDB::get_instance(anim_target_id))) {
		sprite->pause();
	}
	if (Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(ObjectDB::get_instance(anim_target_id))) {
		skeleton->stop();
		if (anim_skeleton_backup_valid) {
			const int count = std::min(skeleton->get_bone_count(), (int)anim_skeleton_pose_backup.size());
			for (int bone = 0; bone < count; ++bone) {
				const SkeletonAnimPoseBackup &pose = anim_skeleton_pose_backup[(size_t)bone];
				skeleton->set_bone_pose_position(bone, pose.position);
				skeleton->set_bone_pose_quaternion(bone, pose.rotation);
				skeleton->set_bone_pose_scale(bone, pose.scale);
			}
			if (anim_skeleton_previous_playing && !anim_skeleton_previous_clip.empty()) {
				skeleton->play(anim_skeleton_previous_clip);
				skeleton->seek(anim_skeleton_previous_time);
			}
		}
	}
	anim_skeleton_pose_backup.clear();
	anim_skeleton_backup_valid = false;
	anim_skeleton_previous_clip.clear();
	anim_skeleton_previous_time = 0.0;
	anim_skeleton_previous_playing = false;
	// Restaure dans l'ordre inverse (la première valeur mise de côté est la bonne).
	for (auto it = anim_backup.rbegin(); it != anim_backup.rend(); ++it) {
		if (Object *object = ObjectDB::get_instance(it->id)) {
			object->set(it->property, it->value);
		}
	}
	anim_backup.clear();
}

// La lecture des pistes se fait exclusivement sur la copie de prévisualisation.
void EditorNode::_anim_preview_apply(AnimationPlayer *player) {
    if (!player || !player->has_animation(anim_current)) return;
    auto *copy = Object::cast_to<AnimationPlayer>(_anim_preview_node(player));
    if (!copy) return;
    copy->set_animations(player->get_animations());
    copy->apply(anim_current, anim_time);
}

void EditorNode::_anim_clear_workspace() {
    if (anim_preview_tree) { memdelete(anim_preview_tree); anim_preview_tree = nullptr; }
    anim_preview_root = nullptr;
    anim_preview_built_target=0;
    if (anim_preview_viewport.is_valid()) {
        if (auto *rs = RenderingServer3D::get_singleton()) rs->free_rid(anim_preview_viewport);
        anim_preview_viewport = RID();
    }
    anim_preview_dirty = true;
    anim_inspected_rig = 0;
    anim_inspected_bone = -1;
    anim_graph_playing = false;
}

Node *EditorNode::_anim_preview_node(Node *original) const {
    if (!original || !scene_root || !anim_preview_root) return nullptr;
    if (original == scene_root) return anim_preview_root;
    if (!scene_root->is_ancestor_of(original)) return nullptr;
    return anim_preview_root->get_node_or_null(scene_root->get_path_to(original));
}

namespace {
void copy_preview_rigs(Node *original, Node *copy) {
    if (!original || !copy) return;
    auto *src = Object::cast_to<Skeleton3D>(original);
    auto *dst = Object::cast_to<Skeleton3D>(copy);
    if (src && dst) {
        dst->clear_bones();
        for (int i = 0; i < src->get_bone_count(); ++i) dst->add_bone(src->get_bone_name(i));
        for (int i = 0; i < src->get_bone_count(); ++i) {
            dst->set_bone_parent(i, src->get_bone_parent(i));
            dst->set_bone_rest(i, src->get_bone_rest_position(i), src->get_bone_rest_quaternion(i).get_euler(), src->get_bone_rest_scale(i));
        }
        dst->apply_pose(src->capture_pose());
    }
    const int count = std::min(original->get_child_count(), copy->get_child_count());
    for (int i = 0; i < count; ++i) copy_preview_rigs(original->get_child(i), copy->get_child(i));
}
void update_preview_meshes(Node *node) {
    if (!node) return;
    if (auto *mesh=Object::cast_to<MeshInstance3D>(node)) mesh->update_preview_skin();
    for (Node *child:node->get_children_vector()) update_preview_meshes(child);
}
Skeleton3D *first_preview_rig(Node *node) {
    if (!node) return nullptr;
    if (auto *s = Object::cast_to<Skeleton3D>(node)) return s;
    for (Node *child : node->get_children_vector()) if (auto *s = first_preview_rig(child)) return s;
    return nullptr;
}
}
namespace {
void isolate_preview(Node *node,Node *subject) {
    if (!node || !subject) return;
    bool related=node==subject || node->is_ancestor_of(subject) || subject->is_ancestor_of(node);
    if (!related) {
        if (auto *spatial=Object::cast_to<Node3D>(node)) {
            if (!Object::cast_to<Light3D>(node)) spatial->set_visible(false);
        }
    }
    for (Node *child:node->get_children_vector()) isolate_preview(child,subject);
}
}
void EditorNode::_anim_build_workspace() {
    if (!anim_preview_dirty || !scene_root || ImGui::IsMouseDown(ImGuiMouseButton_Left)) return;
    const bool was_playing = anim_graph_playing;
    const bool same_target=anim_preview_built_target==anim_target_id;
    int selected_bone=anim_inspected_bone; ObjectID selected_rig=anim_inspected_rig;
    Vector3 camera_target=anim_camera_target; float distance=anim_camera_distance;
    _anim_clear_workspace();
    anim_graph_playing = was_playing;
    if (same_target) { anim_inspected_bone=selected_bone; anim_inspected_rig=selected_rig; }
    anim_preview_built_target=anim_target_id;
    anim_preview_tree = memnew(SceneTree(true, 1));
    anim_preview_root = scene_root->duplicate();
    if (!anim_preview_root) { _anim_clear_workspace(); return; }
    copy_preview_rigs(scene_root, anim_preview_root);
    anim_preview_tree->get_root()->add_child(anim_preview_root);
    if (anim_isolate_subject && !anim_preview_subject.empty()) {
        Node *subject=anim_preview_subject=="." ? anim_preview_root : anim_preview_root->get_node_or_null(anim_preview_subject);
        if (subject) isolate_preview(anim_preview_root,subject);
    }
    anim_preview_dirty = false;
    Node *target = Object::cast_to<Node>(ObjectDB::get_instance(anim_target_id));
    Node *focus = _anim_preview_node(target);
    if (Object::cast_to<AnimationPlayer>(focus) || Object::cast_to<AnimationTree>(focus))
        focus = focus->get_parent();
    if (!anim_preview_subject.empty()) {
        Node *subject=anim_preview_subject=="."?anim_preview_root:anim_preview_root->get_node_or_null(anim_preview_subject);
        if (subject) focus=subject;
    }
    if (same_target) { anim_camera_target=camera_target; anim_camera_distance=distance; return; }
    AABB bounds;
    if (focus && _get_world_aabb(focus, bounds)) {
        anim_camera_target = bounds.get_center();
        anim_camera_distance = std::max(1.0f, bounds.size.length() * 1.5f);
    } else if (auto *n = Object::cast_to<Node3D>(focus)) {
        anim_camera_target = n->get_global_position();
        anim_camera_distance = 6;
    }
}
void EditorNode::_draw_anim_preview() {
    _anim_build_workspace();
    if (auto *source=Object::cast_to<AnimatedSprite2D>(ObjectDB::get_instance(anim_target_id))) {
        auto *sprite=Object::cast_to<AnimatedSprite2D>(_anim_preview_node(source));
        if (!sprite) return;
        if (anim_playing && sprite->has_animation(anim_current)) {
            if (sprite->get_animation()!=anim_current) sprite->play(anim_current);
            if (sprite->is_playing()) sprite->advance(frame_delta * anim_preview_speed);
            if (!sprite->is_playing()) anim_playing=false;
        } else if (sprite->is_playing()) sprite->pause();
        Ref<Texture2D> texture=sprite->get_texture();
        if (!texture.is_valid()) { ImGui::TextDisabled("Texture absente."); return; }
        int cols=std::max(1,sprite->get_hframes()), rows=std::max(1,sprite->get_vframes());
        int frame=std::clamp(sprite->get_frame(),0,cols*rows-1);
        float u0=(frame%cols)/(float)cols, v0=(frame/cols)/(float)rows;
        float u1=u0+1.0f/cols, v1=v0+1.0f/rows;
        if (sprite->is_flipped_h()) std::swap(u0,u1);
        if (sprite->is_flipped_v()) std::swap(v0,v1);
        float aspect=(texture->get_width()/(float)cols)/std::max(1.0f,texture->get_height()/(float)rows);
        float height=std::min(280.0f,ImGui::GetWindowHeight()*.35f);
        float width=std::min(ImGui::GetContentRegionAvail().x,height*aspect);
        ImGui::Image((ImTextureID)(intptr_t)RenderingServer::get_singleton()->texture_get_native(texture->get_rid()),
            ImVec2(width,width/aspect),ImVec2(u0,v0),ImVec2(u1,v1));
        ImGui::Text("Image %d",frame);
        return;
    }
    auto *rs = RenderingServer3D::get_singleton();
    if (!rs || !rs->is_available() || !anim_preview_tree || !anim_preview_root) {
        ImGui::TextDisabled("Aperçu 3D indisponible.");
        return;
    }
    Node *target = Object::cast_to<Node>(ObjectDB::get_instance(anim_target_id));
    Node *copy = _anim_preview_node(target);
    if (auto *player=Object::cast_to<AnimationPlayer>(copy))
        if (player->has_animation(anim_current)) player->apply(anim_current,anim_time);
    Node *focus = copy;
    if (Object::cast_to<AnimationPlayer>(copy) || Object::cast_to<AnimationTree>(copy)) focus = copy->get_parent();
    if (!anim_preview_subject.empty())
        if (Node *subject=anim_preview_subject=="." ? anim_preview_root : anim_preview_root->get_node_or_null(anim_preview_subject)) focus=subject;
    if (ImGui::Checkbox("Isoler l'objet",&anim_isolate_subject)) anim_preview_dirty=true;
    ImGui::SameLine();
    if (ImGui::BeginCombo("Objet de reference",anim_preview_subject.empty()?"Automatique":anim_preview_subject.c_str())) {
        if (ImGui::Selectable("Automatique",anim_preview_subject.empty())) { anim_preview_subject.clear(); anim_preview_built_target=0; anim_preview_dirty=true; }
        std::vector<String> paths; _collect_paths(scene_root,scene_root,paths);
        for (const String &path:paths) {
            Node *n=path=="."?scene_root:scene_root->get_node_or_null(path);
            if (Object::cast_to<Node3D>(n) && ImGui::Selectable(path.c_str(),anim_preview_subject==path)) {
                anim_preview_subject=path; anim_preview_built_target=0; anim_preview_dirty=true;
            }
        }
        ImGui::EndCombo();
    }
    Skeleton3D *rig = first_preview_rig(focus);
    if (auto *preview_rig = Object::cast_to<Skeleton3D>(copy)) {
        if (!anim_current.empty() && preview_rig->has_animation(anim_current) && !anim_rig_pose_edit) {
            if (preview_rig->get_current_animation() != anim_current) {
                preview_rig->set_blend_time(0);
                preview_rig->play(anim_current);
                preview_rig->stop();
            }
            if (anim_playing) {
                anim_time += frame_delta * anim_preview_speed;
                double length = preview_rig->get_animation_length(anim_current);
                if (length > 0 && anim_time >= length) {
                    if (anim_rig_loop) anim_time = std::fmod(anim_time, length);
                    else { anim_time = length; anim_playing = false; }
                }
            }
            preview_rig->seek(anim_time);
        }
    }
    if (auto *tree = Object::cast_to<AnimationTree>(copy)) {
        for (const auto &entry:anim_graph_parameters.map())
            tree->set_parameter(entry.first.as_string(),(float)entry.second.as_float());
        if (anim_graph_playing) {
            if (!tree->is_active()) tree->set_active(true);
            tree->advance(frame_delta);
        }
    }
    if (imu_live && anim_target_id==motion_rig_id) {
        if (auto *rig=Object::cast_to<Skeleton3D>(copy)) {
            mex::AnimationPose pose;
            if (imu_provider.read_pose(pose)) rig->apply_pose(pose);
        }
    }
    if (motion_recorder.is_recording()) {
        if (anim_target_id!=motion_rig_id) motion_recorder.stop();
        else if (auto *rig=Object::cast_to<Skeleton3D>(copy))
            motion_recorder.sample(frame_delta,rig->capture_pose());
    }
    update_preview_meshes(anim_preview_root);
    ImGui::Checkbox("Os##preview", &anim_preview_bones);
    ImGui::SameLine(); ImGui::Checkbox("Grille##preview", &anim_preview_grid);
    ImGui::SameLine(); ImGui::Checkbox("Axes##preview", &anim_preview_axes);
    ImGui::SameLine(); ImGui::Checkbox("Noms##preview", &anim_preview_names);
    ImGui::SameLine(); ImGui::Checkbox("Trajectoire##preview", &anim_trajectory);
    if (auto *skeleton=Object::cast_to<Skeleton3D>(target)) {
        if (ImGui::Checkbox("Peindre les poids",&anim_skin_paint) && anim_skin_paint) {
            anim_playing=false; anim_rig_pose_edit=true;
            if (auto *r=Object::cast_to<Skeleton3D>(copy)) r->reset_bone_poses();
        }
        if (anim_skin_paint) {
            ImGui::DragFloat("Rayon pinceau",&anim_skin_radius,.01f,.001f,100);
            ImGui::SliderFloat("Force",&anim_skin_strength,0,1);
            ImGui::Checkbox("Effacer",&anim_skin_erase);
            ImGui::InputInt("Os miroir (-1 aucun)",&anim_skin_mirror);
            ImGui::TextDisabled("Selectionnez un os. Peignez sur la surface du maillage au repos.");
        }
    }
    if (Object::cast_to<Skeleton3D>(target)) {
        const char *tools[]={"Deplacer","Tourner","Echelle"};
        ImGui::Combo("Outil de pose",&anim_pose_tool,tools,3);
        ImGui::Checkbox("Repere global",&anim_pose_global);
        ImGui::SameLine(); ImGui::Checkbox("Aimantation",&anim_pose_snap);
        if (anim_pose_snap) {
            ImGui::DragFloat("Pas de deplacement",&anim_snap_move,.01f,.001f,100);
            ImGui::DragFloat("Pas de rotation (deg)",&anim_snap_angle,1,1,180);
            ImGui::DragFloat("Pas d'echelle",&anim_snap_scale,.01f,.001f,10);
        }
    }
    if (rig && !Object::cast_to<Skeleton3D>(target)) {
        if (ImGui::SmallButton("Ouvrir le squelette")) {
            Node *original=scene_root->get_node_or_null(anim_preview_root->get_path_to(rig));
            if (original) _select(original);
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Cadrer")) {
        AABB box;
        if (focus && _get_world_aabb(focus, box)) {
            anim_camera_target = box.get_center();
            anim_camera_distance = std::max(1.0f, box.size.length() * 1.5f);
        }
    }
    ImVec2 size = ImGui::GetContentRegionAvail();
    size.y = std::max(180.0f, std::min(320.0f * EditorUI::scale, ImGui::GetWindowHeight() * .40f));
    size.x = std::max(size.x, 32.0f);
    const int w = std::max(32, (int)size.x), h = std::max(32, (int)size.y);
    if (!anim_preview_viewport.is_valid()) anim_preview_viewport = rs->viewport_create(w, h);
    else if (rs->viewport_get_size(anim_preview_viewport) != Size2((real_t)w, (real_t)h))
        rs->viewport_set_size(anim_preview_viewport, w, h);
    RenderingServer3D::CameraData camera;
    camera.transform.basis = Basis::from_euler(Vector3(anim_camera_pitch, anim_camera_yaw, 0));
    camera.transform.origin = anim_camera_target + camera.transform.basis.get_column(2) * anim_camera_distance;
    camera.fov = 60;
    camera.z_near = .02f; camera.z_far = std::max(2000.0f, anim_camera_distance * 20);
    std::vector<RenderingServer3D::Line> lines, overlay;
    if (anim_preview_grid) {
        float step = std::max(.1f, std::pow(10.0f, std::floor(std::log10(anim_camera_distance / 5))));
        for (int i=-20;i<=20;++i) {
            float x = std::floor(anim_camera_target.x / step)*step+i*step;
            float z = std::floor(anim_camera_target.z / step)*step+i*step;
            Color c(.55f,.6f,.68f,.3f);
            lines.push_back({Vector3(x,0,anim_camera_target.z-20*step),Vector3(x,0,anim_camera_target.z+20*step),c});
            lines.push_back({Vector3(anim_camera_target.x-20*step,0,z),Vector3(anim_camera_target.x+20*step,0,z),c});
        }
    }
    std::vector<Vector3> bone_positions;
    if (rig && anim_preview_bones) {
        const auto &poses = rig->get_bone_global_poses();
        for (const auto &pose : poses) bone_positions.push_back(rig->get_global_transform().xform(pose.origin));
        for (int i=0;i<rig->get_bone_count();++i) {
            int parent=rig->get_bone_parent(i);
            Color color = i == anim_inspected_bone ? Color(1,.65f,.15f,1) : Color(.3f,.85f,1,1);
            if (parent>=0 && parent<(int)bone_positions.size()) overlay.push_back({bone_positions[parent],bone_positions[i],color});
            if (anim_preview_axes) {
                Basis basis=rig->get_global_transform().basis*poses[i].basis;
                const Color colors[]={Color(1,.25f,.25f,1),Color(.25f,1,.3f,1),Color(.3f,.5f,1,1)};
                for (int axis=0;axis<3;++axis)
                    overlay.push_back({bone_positions[i],bone_positions[i]+basis.get_column(axis).normalized()*anim_camera_distance*.025f,colors[axis]});
            }
            float r=anim_camera_distance*.012f;
            overlay.push_back({bone_positions[i]-Vector3(r,0,0),bone_positions[i]+Vector3(r,0,0),color});
            overlay.push_back({bone_positions[i]-Vector3(0,r,0),bone_positions[i]+Vector3(0,r,0),color});
        }
    }
    if (rig && anim_trajectory && rig->get_bone_count()>0 && rig->has_animation(anim_current)) {
        int bone=anim_inspected_bone>=0 && anim_inspected_bone<rig->get_bone_count()?anim_inspected_bone:0;
        if (anim_trajectory_points.empty() || anim_trajectory_clip!=anim_current || anim_trajectory_bone!=bone) {
            anim_trajectory_points.clear();
            anim_trajectory_clip=anim_current; anim_trajectory_bone=bone;
            std::vector<int> chain;
            for (int i=bone;i>=0 && i<rig->get_bone_count() && chain.size()<(size_t)rig->get_bone_count();i=rig->get_bone_parent(i))
                chain.push_back(i);
            std::reverse(chain.begin(),chain.end());
            double length=rig->get_animation_length(anim_current);
            for (int sample=0;sample<=48;++sample) {
                mex::AnimationPose pose;
                if (!rig->sample_animation_pose(anim_current,length*sample/48,pose)) break;
                Transform3D transform;
                bool valid=true;
                for (int i:chain) {
                    if (i>=(int)pose.bones.size()) { valid=false; break; }
                    const auto &b=pose.bones[i];
                    transform=transform*Transform3D(b.rotation.to_basis().scaled_local(b.scale),b.position);
                }
                if (valid) anim_trajectory_points.push_back(rig->get_global_transform().xform(transform.origin));
            }
        }
        for (size_t i=1;i<anim_trajectory_points.size();++i)
            overlay.push_back({anim_trajectory_points[i-1],anim_trajectory_points[i],Color(1,.65f,.15f,1)});
    }
    RenderingServer3D::RenderExtras extras;
    extras.lines=&lines; extras.overlay_lines=&overlay;
    extras.fallback_background=Color(.13f,.15f,.19f,1);
    rs->render(anim_preview_viewport, anim_preview_tree->get_scenario(), camera, extras);
    ImVec2 origin=ImGui::GetCursorScreenPos();
    auto *render2d=RenderingServer::get_singleton();
    ImGui::Image((ImTextureID)(intptr_t)render2d->texture_get_native(rs->viewport_get_texture(anim_preview_viewport)), size);
    const auto &io=ImGui::GetIO();
    MeshInstance3D *paint_mesh=nullptr;
    MeshInstance3D *paint_copy=nullptr;
    if (anim_skin_paint) {
        if (auto *skeleton=Object::cast_to<Skeleton3D>(target)) {
            int index=0;
            for (Node *child:skeleton->get_children_vector()) {
                if (auto *m=Object::cast_to<MeshInstance3D>(child)) {
                    if (index++==anim_skin_mesh) paint_mesh=m;
                }
            }
            paint_copy=Object::cast_to<MeshInstance3D>(_anim_preview_node(paint_mesh));
        }
    }
    if (paint_mesh && paint_copy && paint_copy->get_mesh().is_valid() && anim_inspected_bone>=0) {
        auto *draw=ImGui::GetWindowDrawList();
        draw->PushClipRect(origin,ImVec2(origin.x+size.x,origin.y+size.y),true);
        Basis inv=camera.transform.basis.transposed();
        float focal=size.y/(2*std::tan(60.0f*3.14159265f/360));
        const auto &vertices=paint_copy->get_mesh()->get_vertices();
        int nearest=-1; float best=18;
        size_t stride=std::max((size_t)1,vertices.size()/5000);
        for (size_t i=0;i<vertices.size();++i) {
            Vector3 world=paint_copy->get_global_transform().xform(vertices[i].position);
            Vector3 p=inv.xform(world-camera.transform.origin);
            if (p.z>=-.02f) continue;
            float x=origin.x+size.x*.5f+p.x*focal/-p.z, y=origin.y+size.y*.5f-p.y*focal/-p.z;
            float dx=x-io.MousePos.x,dy=y-io.MousePos.y,dist=std::sqrt(dx*dx+dy*dy);
            if (dist<best) { best=dist; nearest=(int)i; }
            if (i%stride==0) {
                float weight=std::clamp(paint_mesh->get_skin_weight((int)i,anim_inspected_bone),0.0f,1.0f);
                draw->AddCircleFilled(ImVec2(x,y),2,IM_COL32((int)(255*weight),70,(int)(255*(1-weight)),210));
            }
        }
        draw->PopClipRect();
        if (ImGui::IsItemHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Left) && nearest>=0) {
            if (paint_mesh->paint_skin_weight(anim_inspected_bone,vertices[nearest].position,anim_skin_radius,
                    anim_skin_strength,anim_skin_erase,anim_skin_mirror)) {
                paint_copy->set_skin_weights(paint_mesh->get_skin_weights());
                anim_skin_stroke=true;
            }
        }
    }
    if (anim_skin_stroke && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        anim_skin_stroke=false; _mark_modified();
    }
    if (anim_preview_names && rig) {
        auto *draw=ImGui::GetWindowDrawList();
        draw->PushClipRect(origin,ImVec2(origin.x+size.x,origin.y+size.y),true);
        Basis inv=camera.transform.basis.transposed();
        float focal=size.y/(2*std::tan(60.0f*3.14159265f/360));
        for (int i=0;i<(int)bone_positions.size();++i) {
            Vector3 p=inv.xform(bone_positions[i]-camera.transform.origin);
            if (p.z<-.02f) draw->AddText(ImVec2(origin.x+size.x*.5f+p.x*focal/-p.z,
                origin.y+size.y*.5f-p.y*focal/-p.z),IM_COL32_WHITE,rig->get_bone_name(i).c_str());
        }
        draw->PopClipRect();
    }
    if (ImGui::IsItemHovered()) {

        if (ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
            anim_camera_yaw -= io.MouseDelta.x*.008f;
            anim_camera_pitch = Math::clamp(anim_camera_pitch-io.MouseDelta.y*.008f,-1.5f,1.5f);
        }
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            float unit=anim_camera_distance/size.y;
            anim_camera_target += camera.transform.basis.get_column(1)*(io.MouseDelta.y*unit)
                - camera.transform.basis.get_column(0)*(io.MouseDelta.x*unit);
        }
        if (io.MouseWheel != 0) anim_camera_distance=std::clamp(anim_camera_distance*std::pow(.85f,io.MouseWheel),.1f,10000.0f);
        if (!anim_skin_paint && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && rig && anim_preview_bones) {
            Basis inv=camera.transform.basis.transposed();
            float best=14.0f; int picked=-1;
            float focal=size.y/(2*std::tan(60.0f*3.14159265f/360));
            for (int i=0;i<(int)bone_positions.size();++i) {
                Vector3 p=inv.xform(bone_positions[i]-camera.transform.origin);
                if (p.z>=-.02f) continue;
                float dx=origin.x+size.x*.5f+p.x*focal/-p.z-io.MousePos.x;
                float dy=origin.y+size.y*.5f-p.y*focal/-p.z-io.MousePos.y;
                float d=std::sqrt(dx*dx+dy*dy);
                if (d<best) { best=d; picked=i; }
            }
            if (picked>=0) {
                anim_inspected_bone=picked;
                if (Object::cast_to<Skeleton3D>(target)) {
                    anim_drag_bone=picked;
                    anim_drag_position=rig->get_bone_pose_position(picked);
                    anim_drag_rotation=rig->get_bone_pose_quaternion(picked);
                    anim_drag_scale=rig->get_bone_pose_scale(picked);
                }
            }
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) anim_drag_bone=-1;
    if (rig && Object::cast_to<Skeleton3D>(target) && anim_drag_bone>=0 &&
        anim_drag_bone<rig->get_bone_count() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        int i=anim_drag_bone;
        anim_playing=false; anim_rig_pose_edit=true;
        ImVec2 drag=ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
        auto snap=[](float value,float step) { return step>0?std::round(value/step)*step:value; };
        Basis parent=rig->get_global_transform().basis;
        int p=rig->get_bone_parent(i);
        if (p>=0) parent=parent*rig->get_bone_global_poses()[p].basis;
        parent=parent.orthonormalized();
        if (anim_pose_tool==0) {
            float unit=anim_camera_distance*1.15f/size.y;
            Vector3 world=(camera.transform.basis.get_column(0)*drag.x-camera.transform.basis.get_column(1)*drag.y)*unit;
            if (anim_pose_snap && anim_pose_global) for (int a=0;a<3;++a) world[a]=snap(world[a],anim_snap_move);
            Vector3 local=parent.inverse().xform(world);
            if (!anim_pose_global) local=anim_drag_rotation.inverse().xform(local);
            if (anim_pose_snap && !anim_pose_global) for (int a=0;a<3;++a) local[a]=snap(local[a],anim_snap_move);
            if (!anim_pose_global) local=anim_drag_rotation.xform(local);
            rig->set_bone_pose_position(i,anim_drag_position+local);
        } else if (anim_pose_tool==1) {
            float x=drag.y*.01f,y=drag.x*.01f;
            if (anim_pose_snap) { float step=anim_snap_angle*.0174532925f; x=snap(x,step); y=snap(y,step); }
            if (anim_pose_global) {
                Vector3 ax=parent.inverse().xform(camera.transform.basis.get_column(0));
                Vector3 ay=parent.inverse().xform(camera.transform.basis.get_column(1));
                rig->set_bone_pose_quaternion(i,(Quaternion(ay,y)*Quaternion(ax,x)*anim_drag_rotation).normalized());
            } else rig->set_bone_pose_quaternion(i,(anim_drag_rotation*Quaternion(Vector3(0,1,0),y)*
                    Quaternion(Vector3(1,0,0),x)).normalized());
        } else {
            float f=std::clamp(1+drag.x*.01f,.1f,10.0f);
            Vector3 scale=anim_drag_scale*f;
            if (anim_pose_snap) for (int a=0;a<3;++a) scale[a]=std::max(.001f,snap(scale[a],anim_snap_scale));
            rig->set_bone_pose_scale(i,scale);
        }
    }
    ImGui::TextDisabled("Clic droit : orbite  |  Milieu : déplacer  |  Molette : zoom");
}

// ---------------------------------------------------------------------------
// Dock
// ---------------------------------------------------------------------------
void EditorNode::_draw_animation_dock() {
	// La cible suit la sélection, mais reste affichée quand on sélectionne un autre nœud
	// (pour pouvoir le déplacer puis poser une clé).
	Node *selected = _get_selected();
	if (selected && selected->get_instance_id() != anim_target_id &&
			(Object::cast_to<AnimationPlayer>(selected) || Object::cast_to<AnimationTree>(selected) ||
			 Object::cast_to<AnimatedSprite2D>(selected) || Object::cast_to<Skeleton3D>(selected))) {
		_anim_end_preview();
		anim_target_id = selected->get_instance_id();
		anim_target_path = scene_root ? scene_root->get_path_to(selected) : String();
		if (selected == scene_root) {
			anim_target_path = ".";
		}
		anim_current.clear();
		anim_time = 0;
		anim_selected_key = -1;
		focus_animation = true;
        animation_workspace_open = true;
        anim_preview_dirty = true;
        anim_rig_pose_edit = false;
        anim_preview_subject.clear();
	}
	Node *target = Object::cast_to<Node>(ObjectDB::get_instance(anim_target_id));
	if (!target && scene_root && !anim_target_path.empty()) {
		// Après une annulation, la scène est reconstruite : on retrouve la cible par son chemin.
		Node *found = anim_target_path == "." ? scene_root : scene_root->get_node_or_null(anim_target_path);
		if (found && (Object::cast_to<AnimationPlayer>(found) || Object::cast_to<AnimationTree>(found) ||
				Object::cast_to<AnimatedSprite2D>(found) || Object::cast_to<Skeleton3D>(found))) {
			target = found;
			anim_target_id = found->get_instance_id();
		} else {
			anim_target_path.clear();
			anim_target_id = 0;
		}
	}

	if (!animation_workspace_open || !target) return;
	if (focus_animation) {
		ImGui::SetNextWindowFocus();
		focus_animation = false;
	}
	ImGui::SetNextWindowSize(ImVec2(1050 * EditorUI::scale, 760 * EditorUI::scale), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("MEX Animation Studio###AnimationWorkspace", &animation_workspace_open)) {
        if (!animation_workspace_open) { _anim_end_preview(); _anim_clear_workspace(); }
		ImGui::End();
		return;
	}
	if (!target) {
		EditorUI::hint("Sélectionnez un AnimatedSprite2D, un AnimationPlayer, un AnimationTree ou un Skeleton3D.");
		ImGui::End();
		return;
	}
    if (!animation_workspace_open) {
        _anim_end_preview(); _anim_clear_workspace(); ImGui::End(); return;
    }
    ImGui::TextUnformatted("Aperçu de la scène");
    _draw_anim_preview();
    ImGui::Separator();
	const bool editable = _is_editable(target);
	ImGui::BeginDisabled(!editable);
	if (AnimatedSprite2D *sprite = Object::cast_to<AnimatedSprite2D>(target)) {
		_draw_animated_sprite_editor(sprite);
	} else if (AnimationPlayer *player = Object::cast_to<AnimationPlayer>(target)) {
		_draw_animation_player_editor(player);
	} else if (AnimationTree *tree = Object::cast_to<AnimationTree>(target)) {
		_draw_animation_tree_editor(tree);
	} else if (Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(target)) {
		_draw_skeleton_animation_editor(skeleton);
	}
	ImGui::EndDisabled();
	ImGui::End();
}

// ---------------------------------------------------------------------------
// Skeleton3D : prévisualisation des clips importés avec le modèle réellement rendu
// dans le viewport 3D. Les poses d'origine sont sauvegardées et restaurées à la fin.
// ---------------------------------------------------------------------------
void EditorNode::_draw_skeleton_animation_editor(Skeleton3D *skeleton) {
    auto *preview = Object::cast_to<Skeleton3D>(_anim_preview_node(skeleton));
    if (anim_inspected_rig != skeleton->get_instance_id()) {
        anim_inspected_rig = skeleton->get_instance_id();
        anim_inspected_bone = -1;
    }
    if (ImGui::BeginTabBar("##rig_workspace")) {
        if (ImGui::BeginTabItem("Clips")) {
            Array clips = skeleton->get_animation_list();
            if (!skeleton->has_animation(anim_current)) {
                anim_current = clips.size() ? clips[0].as_string() : String();
                anim_time=0; anim_playing=false;
            }
            if (ImGui::BeginCombo("Clip", anim_current.empty() ? "(aucun)" : anim_current.c_str())) {
                for (const Variant &v:clips.vec()) {
                    String name=v.as_string();
                    if (ImGui::Selectable(name.c_str(),name==anim_current)) {
                        anim_current=name; anim_time=0; anim_playing=false; anim_rig_pose_edit=false;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::InputText("Nom du nouveau clip",&anim_rig_new_name);
            if (ImGui::Button("Creer un clip")) {
                String name=str_strip(anim_rig_new_name);
                if (skeleton->add_pose_clip(name,1)) {
                    anim_current=name; anim_time=0; anim_playing=false; anim_rig_pose_edit=true;
                    anim_rig_new_name.clear(); _mark_modified();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Supprimer le clip")) {
                if (skeleton->remove_pose_clip(anim_current)) {
                    anim_current.clear(); anim_playing=false; _mark_modified();
                }
            }
            float length=skeleton->get_animation_length(anim_current);
            if (skeleton->get_authored_clips().has(Variant(anim_current))) {
                float edited=length;
                if (ImGui::DragFloat("Duree du clip",&edited,.05f,.01f,600) && skeleton->set_pose_clip_length(anim_current,edited)) {
                    length=edited; anim_time=std::min(anim_time,(double)length); _mark_modified();
                }
            }
            ImGui::BeginDisabled(length<=0);
            if (ImGui::Button(anim_playing ? "Pause" : "Lire")) {
                anim_playing=!anim_playing; anim_rig_pose_edit=false;
                if (anim_time>=length) anim_time=0;
            }
            ImGui::SameLine();
            if (ImGui::Button("Replay")) { anim_time=0; anim_playing=true; anim_rig_pose_edit=false; }
            ImGui::SameLine(); ImGui::Checkbox("Boucle",&anim_rig_loop);
            ImGui::SliderFloat("Vitesse",&anim_preview_speed,.1f,3.0f);
            float time=(float)anim_time;
            if (ImGui::SliderFloat("Timeline",&time,0,std::max(.01f,length),"%.3f s")) {
                anim_time=time; anim_playing=false; anim_rig_pose_edit=false;
            }
            ImGui::Text("Os selectionne : %s", anim_inspected_bone>=0 && anim_inspected_bone<skeleton->get_bone_count()
                ? skeleton->get_bone_name(anim_inspected_bone).c_str() : "(aucun)");
            ImGui::BeginDisabled(!preview || anim_inspected_bone<0 || anim_inspected_bone>=skeleton->get_bone_count() || length<=0);
            if (ImGui::Button("Poser une cle sur cet os")) {
                int i=anim_inspected_bone;
                if (skeleton->insert_pose_key(anim_current,i,(real_t)anim_time,preview->get_bone_pose_position(i),
                    preview->get_bone_pose_rotation(i),preview->get_bone_pose_scale(i))) {
                    anim_playing=false; _mark_modified();
                }
            }
            ImGui::EndDisabled(); ImGui::EndDisabled();
            if (anim_inspected_bone>=0) {
                Dictionary clips_data=skeleton->get_authored_clips();
                Dictionary clip=clips_data.get(Variant(anim_current),Variant(Dictionary())).as_dictionary();
                Array tracks=clip.get(Variant("tracks"),Variant(Array())).as_array();
                for (const Variant &v:tracks.vec()) {
                    Dictionary track=v.as_dictionary();
                    if ((int)track.get(Variant("bone"),Variant(-1)).as_int()!=anim_inspected_bone ||
                        (int)track.get(Variant("path"),Variant(-1)).as_int()!=0) continue;
                    Array times=track.get(Variant("times"),Variant(Array())).as_array();
                    for (int k=0;k<times.size();++k) {
                        float t=(float)times[k].as_float();
                        ImGui::PushID(k);
                        if (ImGui::SmallButton("Cle")) { anim_time=t; anim_playing=false; anim_rig_pose_edit=false; }
                        ImGui::SameLine(); ImGui::Text("%.3f s",t); ImGui::SameLine();
                        bool removed=ImGui::SmallButton("Retirer") &&
                            skeleton->remove_pose_key(anim_current,anim_inspected_bone,t);
                        ImGui::PopID();
                        if (removed) { _mark_modified(); break; }
                    }
                }
            }
            ImGui::TextDisabled("Les cles sont enregistrees dans la scene avec le squelette.");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Peinture")) {
            int index=0;
            for (Node *child:skeleton->get_children_vector()) if (auto *mesh=Object::cast_to<MeshInstance3D>(child)) {
                ImGui::PushID(index);
                if (ImGui::Selectable(mesh->get_name().c_str(),anim_skin_mesh==index)) anim_skin_mesh=index;
                ImGui::PopID(); ++index;
            }
            ImGui::TextDisabled("Activez le pinceau dans la vue et choisissez l'os dans Squelette.");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Squelette")) {
            if (ImGui::Button("+ Os")) {
                int n=skeleton->get_bone_count();
                String name=String("Os_")+itos(n);
                while (skeleton->find_bone(name)>=0) name=name+"_";
                int bone=skeleton->add_bone(name);
                if (anim_inspected_bone>=0 && anim_inspected_bone<bone) skeleton->set_bone_parent(bone,anim_inspected_bone);
                anim_inspected_bone=bone; _mark_modified();
            }
            ImGui::SameLine();
            if (ImGui::Button("Retirer le dernier os")) {
                if (skeleton->get_source().empty() && skeleton->remove_last_bone()) {
                    anim_inspected_bone=-1; _mark_modified();
                }
            }
            for (int i=0;i<skeleton->get_bone_count();++i) {
                ImGui::PushID(i);
                if (ImGui::Selectable(skeleton->get_bone_name(i).c_str(),anim_inspected_bone==i)) {
                    anim_inspected_bone=i; anim_playing=false;
                }
                ImGui::PopID();
            }
            int i=anim_inspected_bone;
            if (i>=0 && i<skeleton->get_bone_count()) {
                static std::string name;
                if (ImGui::Button("Modifier le nom")) { name=skeleton->get_bone_name(i).c_str(); ImGui::OpenPopup("Nom os"); }
                if (ImGui::BeginPopup("Nom os")) {
                    ImGui::InputText("Nom",&name);
                    if (ImGui::Button("Appliquer") && skeleton->set_bone_name(i,str_strip(name))) {
                        _mark_modified(); ImGui::CloseCurrentPopup();
                    }
                    ImGui::EndPopup();
                }
                int parent=skeleton->get_bone_parent(i);
                if (ImGui::BeginCombo("Parent",parent<0 ? "(racine)" : skeleton->get_bone_name(parent).c_str())) {
                    if (ImGui::Selectable("(racine)",parent<0)) { skeleton->set_bone_parent(i,-1); _mark_modified(); }
                    for (int j=0;j<skeleton->get_bone_count();++j) if (j!=i &&
                        ImGui::Selectable(skeleton->get_bone_name(j).c_str(),parent==j)) {
                        skeleton->set_bone_parent(i,j); _mark_modified();
                    }
                    ImGui::EndCombo();
                }
                Vector3 p=skeleton->get_bone_rest_position(i), r=skeleton->get_bone_rest_quaternion(i).get_euler()*(180.0f/3.14159265f), sc=skeleton->get_bone_rest_scale(i);
                bool changed=ImGui::DragFloat3("Position de repos",&p.x,.01f);
                changed |= ImGui::DragFloat3("Rotation de repos",&r.x,.5f);
                changed |= ImGui::DragFloat3("Echelle de repos",&sc.x,.01f);
                if (changed) { skeleton->set_bone_rest(i,p,r*(3.14159265f/180.0f),sc); _mark_modified(); }
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Pose")) {
            int i=anim_inspected_bone;
            if (preview && i>=0 && i<preview->get_bone_count()) {
                Vector3 p=preview->get_bone_pose_position(i), r=preview->get_bone_pose_rotation(i)*(180.0f/3.14159265f), sc=preview->get_bone_pose_scale(i);
                if (ImGui::DragFloat3("Position",&p.x,.01f)) { anim_playing=false; anim_rig_pose_edit=true; preview->set_bone_pose_position(i,p); }
                if (ImGui::DragFloat3("Rotation",&r.x,.5f)) { anim_playing=false; anim_rig_pose_edit=true; preview->set_bone_pose_rotation(i,r*(3.14159265f/180.0f)); }
                if (ImGui::DragFloat3("Echelle",&sc.x,.01f)) { anim_playing=false; anim_rig_pose_edit=true; preview->set_bone_pose_scale(i,sc); }
                if (ImGui::Button("Repos")) { anim_playing=false; anim_rig_pose_edit=true; preview->reset_bone_pose(i); }
            } else ImGui::TextDisabled("Selectionnez un os dans la vue ou le squelette.");
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Motion Capture",nullptr,motion_tab_requested?ImGuiTabItemFlags_SetSelected:0)) {
            motion_tab_requested=false;
            _draw_motion_capture(skeleton);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

// ---------------------------------------------------------------------------
// AnimatedSprite2D
// ---------------------------------------------------------------------------
void EditorNode::_draw_animated_sprite_editor(AnimatedSprite2D *p_sprite) {
	const int frame_count = std::max(1, p_sprite->get_hframes() * p_sprite->get_vframes());
	Dictionary animations = p_sprite->get_animations();

	ImGui::AlignTextToFramePadding();
	ImGui::Text("%s  -  planche de %d x %d = %d image(s)", p_sprite->get_name().c_str(), p_sprite->get_hframes(), p_sprite->get_vframes(), frame_count);
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
		ImGui::SetTooltip("Le découpage de la texture se règle dans l'inspecteur (Hframes, Vframes).\nLes images sont numérotées de gauche à droite puis de haut en bas, à partir de 0.");
	}
	ImGui::SameLine();
	if (ImGui::Button("+ Animation")) {
		const String name = _unique_name(animations, "animation");
		p_sprite->add_animation(name, 0, frame_count - 1, 8.0f, true);
		_mark_modified();
	}
	if (!anim_backup.empty()) {
		ImGui::SameLine();
		if (ImGui::Button("Arrêter l'aperçu")) {
			_anim_end_preview();
		}
	}
	if (frame_count <= 1) {
		ImGui::TextColored(EditorUI::col(palette.warning), "La texture n'est pas découpée : réglez Hframes / Vframes dans l'inspecteur.");
	}


	String to_remove;
	String rename_from, rename_to;
	if (ImGui::BeginTable("##anims", 8, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY)) {
		ImGui::TableSetupColumn("Nom", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Première", ImGuiTableColumnFlags_WidthFixed, 80);
		ImGui::TableSetupColumn("Dernière", ImGuiTableColumnFlags_WidthFixed, 80);
		ImGui::TableSetupColumn("Images/s", ImGuiTableColumnFlags_WidthFixed, 80);
		ImGui::TableSetupColumn("Boucle", ImGuiTableColumnFlags_WidthFixed, 50);
		ImGui::TableSetupColumn("Au démarrage", ImGuiTableColumnFlags_WidthFixed, 95);
		ImGui::TableSetupColumn("Aperçu", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("##del", ImGuiTableColumnFlags_WidthFixed, 80);
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableHeadersRow();

		const Array names = animations.keys();
		for (const Variant &key : names.vec()) {
			const String name = key.as_string();
			Array data = animations[key].as_array();
			while (data.size() < 4) {
				data.push_back(data.size() == 2 ? Variant(8.0) : data.size() == 3 ? Variant(true) : Variant(0));
			}
			ImGui::PushID(name.c_str());
			ImGui::TableNextRow();

			ImGui::TableNextColumn();
			std::string &buffer = text_edit_buffers["anim_name:" + name];
			if (buffer.empty() && !ImGui::IsAnyItemActive()) {
				buffer = name;
			}
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText("##name", &buffer);
			if (ImGui::IsItemDeactivatedAfterEdit()) {
				const String new_name = str_strip(buffer);
				if (!new_name.empty() && new_name != name && !animations.has(Variant(new_name))) {
					rename_from = name;
					rename_to = new_name;
				} else {
					buffer = name;
				}
			}

			bool changed = false;
			ImGui::TableNextColumn();
			int first = (int)data[0].as_int();
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::DragInt("##first", &first, 0.2f, 0, frame_count - 1)) {
				data[0] = Variant(Math::clamp(first, 0, frame_count - 1));
				changed = true;
			}
			ImGui::TableNextColumn();
			int last = (int)data[1].as_int();
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::DragInt("##last", &last, 0.2f, 0, frame_count - 1)) {
				data[1] = Variant(Math::clamp(last, 0, frame_count - 1));
				changed = true;
			}
			ImGui::TableNextColumn();
			float fps = (float)data[2].as_float();
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::DragFloat("##fps", &fps, 0.1f, 0.1f, 120.0f, "%.1f")) {
				data[2] = Variant((double)Math::clamp(fps, 0.1f, 120.0f));
				changed = true;
			}
			ImGui::TableNextColumn();
			bool loop = data[3].as_bool();
			if (ImGui::Checkbox("##loop", &loop)) {
				data[3] = Variant(loop);
				changed = true;
			}
			ImGui::TableNextColumn();
			bool autoplay = p_sprite->get_autoplay() == name;
			if (ImGui::Checkbox("##auto", &autoplay)) {
				p_sprite->set_autoplay(autoplay ? name : String());
				changed = true;
			}
			if (changed) {
				_mark_modified();
			}

			ImGui::TableNextColumn();
            const bool previewing=anim_playing && anim_current==name;
            if (ImGui::Button(previewing?"Pause":"Lire",ImVec2(-FLT_MIN,0))) {
                anim_current=name; anim_playing=!previewing;
                if (auto *copy=Object::cast_to<AnimatedSprite2D>(_anim_preview_node(p_sprite))) {
                    if (previewing) copy->pause();
                    else { if (copy->get_animation()!=name) copy->stop(); copy->play(name); }
                }
            }
			ImGui::TableNextColumn();
			if (ImGui::Button("Supprimer", ImVec2(-FLT_MIN, 0))) {
				to_remove = name;
			}
			ImGui::PopID();
		}
		ImGui::EndTable();
	}

	if (!to_remove.empty()) {
		_anim_end_preview();
		p_sprite->remove_animation(to_remove);
		if (p_sprite->get_autoplay() == to_remove) {
			p_sprite->set_autoplay(String());
		}
		text_edit_buffers.erase("anim_name:" + to_remove);
		_mark_modified();
	}
	if (!rename_from.empty()) {
		_anim_end_preview();
		const Variant data = animations[Variant(rename_from)];
		animations.erase(Variant(rename_from));
		animations[Variant(rename_to)] = data;
		if (p_sprite->get_autoplay() == rename_from) {
			p_sprite->set_autoplay(rename_to);
		}
		if (p_sprite->get_animation() == rename_from) {
			p_sprite->set_animation(rename_to);
		}
		text_edit_buffers.erase("anim_name:" + rename_from);
		_mark_modified();
	}
}

// ---------------------------------------------------------------------------
// AnimationPlayer
// ---------------------------------------------------------------------------
void EditorNode::_draw_pose_graph_editor(AnimationTree *tree) {
    Dictionary data=tree->get_pose_graph_data();
    Array nodes=data.get(Variant("nodes"),Variant(Array())).as_array();
    int output=(int)data.get(Variant("output"),Variant(-1)).as_int();
    auto commit=[&]() {
        data[Variant("nodes")]=Variant(nodes); data[Variant("output")]=Variant(output);
        if (tree->set_pose_graph_data(data)) { anim_pose_error.clear(); _mark_modified(); return true; }
        anim_pose_error="Connexion refusee : cycle ou noeud inexistant."; return false;
    };
    auto number=[](const Dictionary &d,const char *key,int fallback=-1) {
        return (int)d.get(Variant(key),Variant(fallback)).as_int();
    };
    int next=0;
    for (const Variant &v:nodes.vec()) next=std::max(next,number(v.as_dictionary(),"id")+1);
    if (ImGui::Button("+ Clip") ) {
        Dictionary d; d[Variant("id")]=Variant(next); d[Variant("type")]=Variant(0);
        d[Variant("position")]=Variant(Vector2(20+next*25,20+next*18));
        nodes.push_back(Variant(d)); if(output<0) output=next;
        anim_pose_selected=next; commit();
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Melange")) {
        Dictionary d; d[Variant("id")]=Variant(next); d[Variant("type")]=Variant(1);
        d[Variant("position")]=Variant(Vector2(180+next*20,80));
        nodes.push_back(Variant(d)); anim_pose_selected=next; commit();
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Additif")) {
        Dictionary d; d[Variant("id")]=Variant(next); d[Variant("type")]=Variant(2);
        d[Variant("position")]=Variant(Vector2(180+next*20,140));
        nodes.push_back(Variant(d)); anim_pose_selected=next; commit();
    }
    for (int type=3;type<=5;++type) {
        ImGui::SameLine();
        const char *label=type==3?"+ Vitesse":type==4?"+ Transition":"+ Sortie";
        if (ImGui::Button(label)) {
            Dictionary d; d[Variant("id")]=Variant(next); d[Variant("type")]=Variant(type);
            d[Variant("weight")]=Variant(type==3?1.f:.5f);
            d[Variant("position")]=Variant(Vector2(180+next*20,190));
            nodes.push_back(Variant(d)); anim_pose_selected=next;
            if (type==5) output=next;
            commit();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cadrer##posegraph")) { anim_graph_zoom=1; anim_graph_pan=Vector2(); }
    if (!anim_pose_error.empty()) ImGui::TextColored(ImVec4(1,.5f,.3f,1),"%s",anim_pose_error.c_str());
    std::map<int,ImVec2> centers;
    int selected_index=-1;
    if (ImGui::BeginChild("##pose_graph_canvas",ImVec2(0,ES(300)),true,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)) {
        ImVec2 origin=ImGui::GetCursorScreenPos();
        auto io=ImGui::GetIO();
        if (ImGui::IsWindowHovered()) {
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) anim_graph_pan+=Vector2(io.MouseDelta.x,io.MouseDelta.y);
            if (io.MouseWheel!=0) {
                float z=std::clamp(anim_graph_zoom*std::pow(1.15f,io.MouseWheel),.4f,2.5f);
                Vector2 m(io.MousePos.x-origin.x,io.MousePos.y-origin.y);
                anim_graph_pan=m-(m-anim_graph_pan)*(z/anim_graph_zoom); anim_graph_zoom=z;
            }
        }
        float z=anim_graph_zoom, w=ES(125)*z, h=ES(48)*z;
        auto *draw=ImGui::GetWindowDrawList();
        for (int i=0;i<nodes.size();++i) {
            Dictionary d=nodes[i].as_dictionary(); int id=number(d,"id");
            Vector2 p=d.get(Variant("position"),Variant(Vector2())).as_vector2();
            centers[id]=ImVec2(origin.x+anim_graph_pan.x+p.x*z+w/2,origin.y+anim_graph_pan.y+p.y*z+h/2);
            if (id==anim_pose_selected) selected_index=i;
        }
        for (const Variant &v:nodes.vec()) {
            Dictionary d=v.as_dictionary(); int id=number(d,"id");
            for (const char *key:{"a","b"}) {
                int src=number(d,key); if (!centers.count(src)) continue;
                ImVec2 a=centers[src], b=centers[id];
                draw->AddBezierCubic(ImVec2(a.x+w/2,a.y),ImVec2(a.x+w,a.y),ImVec2(b.x-w,b.y),ImVec2(b.x-w/2,b.y),
                    IM_COL32(105,185,235,255),ES(2));
            }
        }
        for (int i=0;i<nodes.size();++i) {
            Dictionary d=nodes[i].as_dictionary(); int id=number(d,"id"), type=number(d,"type",0);
            ImVec2 c=centers[id], lo(c.x-w/2,c.y-h/2), hi(c.x+w/2,c.y+h/2);
            ImGui::SetCursorScreenPos(lo); ImGui::PushID(id);
            if (ImGui::InvisibleButton("##pose_node",ImVec2(w,h))) anim_pose_selected=id;
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left) && !ImGui::GetIO().KeyShift) {
                Vector2 p=d.get(Variant("position"),Variant(Vector2())).as_vector2();
                p+=Vector2(io.MouseDelta.x/z,io.MouseDelta.y/z);
                d[Variant("position")]=Variant(p); commit(); anim_pose_selected=id;
            }
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left) && ImGui::GetIO().KeyShift)
                anim_pose_link=id;
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && anim_pose_link>=0 && anim_pose_link!=id && type!=0) {
                const char *port=(type==3 || type==5 || ImGui::GetIO().MousePos.y<c.y)?"a":"b";
                int old=number(d,port); d[Variant(port)]=Variant(anim_pose_link);
                if (!commit()) d[Variant(port)]=Variant(old);
                anim_pose_link=-1;
            }
            draw->AddRectFilled(lo,hi,type==0?IM_COL32(50,88,120,255):IM_COL32(87,67,118,255),ES(5));
            draw->AddRect(lo,hi,id==anim_pose_selected?IM_COL32(140,210,255,255):IM_COL32(120,130,150,255),ES(5));
            draw->AddCircleFilled(ImVec2(hi.x,c.y),ES(4),IM_COL32(110,210,255,255));
            if (type!=0) {
                draw->AddCircleFilled(ImVec2(lo.x,c.y-h*.23f),ES(4),IM_COL32(110,210,255,255));
                if (type!=3 && type!=5) draw->AddCircleFilled(ImVec2(lo.x,c.y+h*.23f),ES(4),IM_COL32(110,210,255,255));
            }
            const char *label=type==0?"Clip":type==1?"Melange":type==2?"Additif":type==3?"Vitesse":type==4?"Transition":"Sortie";
            draw->AddText(ImVec2(lo.x+ES(7),lo.y+ES(5)),IM_COL32_WHITE,label);
            if (id==output) draw->AddText(ImVec2(lo.x+ES(7),lo.y+ES(24)),IM_COL32(150,240,180,255),"Sortie");
            ImGui::PopID();
        }
        ImGui::SetCursorScreenPos(origin); ImGui::Dummy(ImVec2(1,ES(245)));
    }
    ImGui::EndChild();
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) anim_pose_link=-1;
    ImGui::TextDisabled("Maj + glisser un noeud vers la moitie haute ou basse d'un melange pour relier.");
    selected_index=-1;
    for (int i=0;i<nodes.size();++i) if (number(nodes[i].as_dictionary(),"id")==anim_pose_selected) selected_index=i;
    if (selected_index<0) return;
    Dictionary d=nodes[selected_index].as_dictionary();
    int type=number(d,"type",0);
    ImGui::Text("Noeud %d",anim_pose_selected);
    if (ImGui::Button("Definir comme sortie")) { output=anim_pose_selected; commit(); }
    ImGui::SameLine();
    if (ImGui::Button("Supprimer le noeud")) {
        int removed=anim_pose_selected; nodes.remove_at(selected_index);
        if (output==removed) output=-1;
        for (const Variant &v:nodes.vec()) {
            Dictionary other=v.as_dictionary();
            for (const char *key:{"a","b"}) if (number(other,key)==removed) other[Variant(key)]=Variant(-1);
        }
        anim_pose_selected=-1; commit(); return;
    }
    if (type==0) {
        String clip=d.get(Variant("clip"),Variant(String())).as_string();
        if (ImGui::InputText("Nom du clip",&clip)) { d[Variant("clip")]=Variant(clip); commit(); }
        if (auto *rig=Object::cast_to<Skeleton3D>(tree->get_node_or_null(tree->get_skeleton_path()))) {
            Array clips=rig->get_animation_list();
            if (ImGui::BeginCombo("Clip du squelette",clip.empty()?"(aucun)":clip.c_str())) {
                for (const Variant &v:clips.vec()) {
                    String name=v.as_string();
                    if (ImGui::Selectable(name.c_str(),name==clip)) { d[Variant("clip")]=Variant(name); commit(); }
                }
                ImGui::EndCombo();
            }
        }
    } else {
        for (const char *key:{"a","b"}) {
            if ((type==3 || type==5) && key[0]=='b') continue;
            int current=number(d,key);
            if (ImGui::BeginCombo(key,current<0?"Deconnecte":itos(current).c_str())) {
                if (ImGui::Selectable("Deconnecte",current<0)) { d[Variant(key)]=Variant(-1); commit(); }
                for (const Variant &v:nodes.vec()) {
                    int id=number(v.as_dictionary(),"id");
                    if (id!=anim_pose_selected && ImGui::Selectable(itos(id).c_str(),current==id)) {
                        int old=number(d,key); d[Variant(key)]=Variant(id);
                        if (!commit()) d[Variant(key)]=Variant(old);
                    }
                }
                ImGui::EndCombo();
            }
        }
        float weight=(float)d.get(Variant("weight"),Variant(.5f)).as_float();
        if (type==3 ? ImGui::SliderFloat("Vitesse",&weight,0,4) : ImGui::SliderFloat("Poids",&weight,0,1)) { d[Variant("weight")]=Variant(weight); commit(); }
        std::string param=d.get(Variant("parameter"),Variant(String())).as_string();
        if (ImGui::InputText("Parametre",&param)) { d[Variant("parameter")]=Variant(param); commit(); }
        if (!param.empty()) {
            float value=(float)anim_graph_parameters.get(Variant(param),Variant(weight)).as_float();
            if (ImGui::SliderFloat("Valeur de previsualisation",&value,0,1)) anim_graph_parameters[Variant(param)]=Variant(value);
        }
    }
}

void EditorNode::_draw_animation_tree_editor(AnimationTree *p_tree) {
    if (ImGui::Button(anim_graph_playing ? "Pause graphe" : "Lire le graphe")) {
        anim_graph_playing = !anim_graph_playing;
    }
    ImGui::SameLine();
    if (ImGui::Button("Rejouer le graphe")) { anim_preview_dirty = true; anim_graph_playing = true; }
    bool pose_mode=p_tree->is_pose_graph_enabled();
    if (ImGui::Checkbox("Graphe de poses",&pose_mode)) { p_tree->set_pose_graph_enabled(pose_mode); _mark_modified(); }
    if (pose_mode) {
        std::string path=p_tree->get_skeleton_path();
        if (ImGui::InputText("Chemin du squelette",&path)) { p_tree->set_skeleton_path(path); _mark_modified(); }
        _draw_pose_graph_editor(p_tree); return;
    }
	const auto &machine = p_tree->get_state_machine();
	const auto &states = machine.state_names();
	const auto &transitions = machine.transition_list();
	ImGui::Text("Graphe d'états  ·  %d état(s)  ·  %d transition(s)", (int)states.size(), (int)transitions.size());
	ImGui::Text("État actif : %s", machine.current_state().empty() ? "(aucun)" : machine.current_state().c_str());
	if (ImGui::Button("+ État")) {
		anim_tree_new_state = "state";
		ImGui::OpenPopup("##animation_tree_new_state");
	}
	if (ImGui::BeginPopup("##animation_tree_new_state")) {
		ImGui::SetNextItemWidth(ES(220));
		ImGui::InputText("Nom", &anim_tree_new_state);
		const String name = str_strip(anim_tree_new_state);
		ImGui::BeginDisabled(name.empty() || machine.has_state(name));
		if (ImGui::Button("Créer")) {
			if (p_tree->add_state(name)) {
				anim_tree_selected_state = name;
				if (states.size() == 1) p_tree->set_initial_state(name);
				_mark_modified();
			}
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::EndPopup();
	}

    if (ImGui::Button("Recentrer le graphe")) { anim_graph_pan=Vector2(); anim_graph_zoom=1; }
    if (auto *preview=Object::cast_to<AnimationTree>(_anim_preview_node(p_tree)))
        ImGui::Text("Etat runtime : %s",preview->get_current_state().c_str());
    if (ImGui::CollapsingHeader("Parametres de previsualisation")) {
        std::vector<String> names;
        for (const auto &tr:transitions)
            if (std::find(names.begin(),names.end(),tr.parameter)==names.end()) names.push_back(tr.parameter);
        for (const String &name:names) {
            float value=(float)anim_graph_parameters.get(Variant(name),Variant(0.0f)).as_float();
            if (ImGui::DragFloat(name.c_str(),&value,.01f)) anim_graph_parameters[Variant(name)]=Variant(value);
        }
    }
	ImGui::SeparatorText("Graphe des états");
	if (ImGui::BeginChild("##animation_tree_graph", ImVec2(0, ES(300)), true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
		ImDrawList *draw = ImGui::GetWindowDrawList();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
        const float available_width = std::max(ES(170), ImGui::GetContentRegionAvail().x);
        const float zoom = anim_graph_zoom;
        const float node_width = ES(170)*zoom, node_height = ES(54)*zoom;
        const float gap_x=ES(35), gap_y=ES(30), outer=ES(12);
        const int columns=3;
        if (ImGui::IsWindowHovered()) {
            const auto &io=ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
                anim_graph_pan += Vector2(io.MouseDelta.x,io.MouseDelta.y);
            if (io.MouseWheel!=0) {
                float next=std::clamp(zoom*std::pow(1.15f,io.MouseWheel),.4f,2.5f);
                Vector2 mouse(io.MousePos.x-origin.x,io.MousePos.y-origin.y);
                anim_graph_pan=mouse-(mouse-anim_graph_pan)*(next/zoom);
                anim_graph_zoom=next;
            }
        }
		Dictionary layout = p_tree->get_graph_layout();
		std::vector<ImVec2> centers(states.size());
		for (size_t i = 0; i < states.size(); ++i) {
	            const Vector2 fallback((outer + (float)(i % columns) * (ES(170) + gap_x)),
                (outer + (float)(i / columns) * (ES(54) + gap_y)));
			const Vector2 at = layout.get(Variant(states[i]), Variant(fallback)).as_vector2();
            centers[i] = ImVec2(origin.x + anim_graph_pan.x + at.x*zoom + node_width*.5f,
                origin.y + anim_graph_pan.y + at.y*zoom + node_height*.5f);
		}
		for (const mex::AnimationTransition &transition : transitions) {
			auto from = std::find(states.begin(), states.end(), transition.from);
			auto to = std::find(states.begin(), states.end(), transition.to);
			if (from == states.end() || to == states.end() || from == to) continue;
			const ImVec2 a = centers[(size_t)(from - states.begin())], b = centers[(size_t)(to - states.begin())];
			const float dx = b.x - a.x, dy = b.y - a.y, length = std::sqrt(dx * dx + dy * dy);
			if (length <= 1.0f) continue;
			const ImVec2 direction(dx / length, dy / length), normal(-direction.y, direction.x);
			const ImVec2 start(a.x + direction.x * ES(55), a.y + direction.y * ES(28));
			const ImVec2 end(b.x - direction.x * ES(55), b.y - direction.y * ES(28));
			draw->AddLine(start, end, IM_COL32(130, 145, 170, 220), ES(2));
			const ImVec2 tip(end.x - direction.x * ES(7), end.y - direction.y * ES(7));
			draw->AddTriangleFilled(tip, ImVec2(tip.x - direction.x * ES(10) + normal.x * ES(5), tip.y - direction.y * ES(10) + normal.y * ES(5)),
					ImVec2(tip.x - direction.x * ES(10) - normal.x * ES(5), tip.y - direction.y * ES(10) - normal.y * ES(5)), IM_COL32(180, 195, 215, 240));
		}
		for (size_t i = 0; i < states.size(); ++i) {
			const std::string &state = states[i];
			const ImVec2 center = centers[i];
			const ImVec2 minimum(center.x - node_width * 0.5f, center.y - node_height * 0.5f);
			const ImVec2 maximum(center.x + node_width * 0.5f, center.y + node_height * 0.5f);
			ImGui::SetCursorScreenPos(minimum);
			ImGui::PushID(state.c_str());
			if (ImGui::InvisibleButton("##state_node", ImVec2(node_width, node_height))) anim_tree_selected_state = state;
			if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
				if (ImGui::GetIO().KeyShift) {
					anim_tree_link_from = state;
				} else {
					const ImVec2 d = ImGui::GetIO().MouseDelta;
                    const Vector2 at((minimum.x-origin.x-anim_graph_pan.x+d.x)/zoom,
                        (minimum.y-origin.y-anim_graph_pan.y+d.y)/zoom);
					layout[Variant(state)] = Variant(at);
					p_tree->set_graph_layout(layout);
					_mark_modified();
				}
			}
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
					!anim_tree_link_from.empty() && anim_tree_link_from != state) {
				anim_tree_from = anim_tree_link_from;
				anim_tree_to = state;
				anim_tree_link_from.clear();
			}
			const bool selected = anim_tree_selected_state == state;
			const bool running = machine.current_state() == state;
			draw->AddRectFilled(minimum, maximum, running ? IM_COL32(45, 112, 94, 245) : IM_COL32(49, 61, 82, 245), ES(7));
			draw->AddRect(minimum, maximum, selected ? IM_COL32(115, 190, 255, 255) : IM_COL32(110, 125, 150, 220), ES(7), 0, selected ? ES(2) : ES(1));
			draw->AddText(ImVec2(minimum.x + ES(10), minimum.y + ES(8)), IM_COL32(240, 244, 250, 255), state.c_str());
			if (machine.initial_state() == state) draw->AddText(ImVec2(minimum.x + ES(10), minimum.y + ES(30)), IM_COL32(160, 220, 190, 255), "Initial");
			if (running) draw->AddCircleFilled(ImVec2(maximum.x - ES(12), minimum.y + ES(12)), ES(4), IM_COL32(110, 245, 175, 255));
			ImGui::PopID();
		}
		ImGui::SetCursorScreenPos(origin);
        ImGui::Dummy(ImVec2(available_width, ES(245)));
	}
	ImGui::EndChild();
	if (!anim_tree_selected_state.empty() && machine.has_state(anim_tree_selected_state)) {
		ImGui::Text("Sélection : %s", anim_tree_selected_state.c_str());
		ImGui::SameLine();
		if (ImGui::SmallButton("Définir initial##graph")) {
			p_tree->set_initial_state(anim_tree_selected_state);
			_mark_modified();
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Supprimer##graph")) {
			p_tree->remove_state(anim_tree_selected_state);
			anim_tree_selected_state.clear();
			_mark_modified();
		}
	}

	ImGui::SeparatorText("Créer une transition");
	ImGui::TextDisabled("Glisser un état pour le déplacer. Maj + glisser vers un état pour préparer une transition.");
	auto choose_state = [&states](const char *label, std::string &selected) {
		if (!states.empty() && std::find(states.begin(), states.end(), selected) == states.end()) selected = states.front();
		const char *preview = selected.empty() ? "(aucun état)" : selected.c_str();
		if (ImGui::BeginCombo(label, preview)) {
			for (const std::string &state : states) {
				if (ImGui::Selectable(state.c_str(), state == selected)) selected = state;
			}
			ImGui::EndCombo();
		}
	};
	choose_state("Depuis", anim_tree_from);
	choose_state("Vers", anim_tree_to);
	ImGui::SetNextItemWidth(ES(180));
	ImGui::InputText("Paramètre", &anim_tree_parameter);
	ImGui::SetNextItemWidth(ES(110));
	ImGui::InputFloat("Seuil", &anim_tree_threshold, 0.05f, 0.25f, "%.2f");
	ImGui::Checkbox("Déclencher si valeur ≥ seuil", &anim_tree_greater_equal);
	ImGui::SetNextItemWidth(ES(110));
	ImGui::InputFloat("Fondu (s)", &anim_tree_cross_fade, 0.05f, 0.25f, "%.2f");
	ImGui::BeginDisabled(states.size() < 2 || anim_tree_from.empty() || anim_tree_to.empty() || anim_tree_from == anim_tree_to || str_strip(anim_tree_parameter).empty() || !std::isfinite(anim_tree_threshold) || !std::isfinite(anim_tree_cross_fade) || anim_tree_cross_fade < 0);
	if (ImGui::Button("Relier les états")) {
		if (p_tree->add_transition(anim_tree_from, anim_tree_to, str_strip(anim_tree_parameter), anim_tree_threshold, anim_tree_greater_equal, anim_tree_cross_fade)) _mark_modified();
	}
	ImGui::EndDisabled();

	ImGui::SeparatorText("Transitions du graphe");
	for (size_t i = 0; i < transitions.size(); ++i) {
		const mex::AnimationTransition transition = transitions[i];
		ImGui::PushID((int)i);
		ImGui::BulletText("%s  →  %s   ·   %s %s %.2f   ·   fondu %.2f s",
				transition.from.c_str(), transition.to.c_str(), transition.parameter.c_str(), transition.greater_equal ? ">=" : "<=",
				transition.threshold, transition.cross_fade);
		ImGui::SameLine();
		if (ImGui::SmallButton("Retirer")) {
			p_tree->remove_transition(transition.from, transition.to, transition.parameter);
			_mark_modified();
			ImGui::PopID();
			break; // the transition vector was modified
		}
		ImGui::PopID();
	}

	ImGui::SeparatorText("Blend spaces");
	AnimationPlayer *player = Object::cast_to<AnimationPlayer>(p_tree->get_node_or_null(p_tree->get_animation_player_path()));
	if (!player) {
		EditorUI::hint("Reliez un AnimationPlayer pour choisir les clips des blend spaces.");
		return;
	}
	const Dictionary animations = player->get_animations();
	const Array animation_names = animations.keys();
	auto choose_animation = [&](const char *label) {
		if (!anim_tree_blend_animation.empty() && !animations.has(Variant(anim_tree_blend_animation))) anim_tree_blend_animation.clear();
		if (anim_tree_blend_animation.empty() && !animation_names.is_empty()) anim_tree_blend_animation = animation_names[0].as_string();
		const char *preview = anim_tree_blend_animation.empty() ? "(aucun clip)" : anim_tree_blend_animation.c_str();
		if (ImGui::BeginCombo(label, preview)) {
			for (const Variant &name_value : animation_names.vec()) {
				const String name = name_value.as_string();
				if (ImGui::Selectable(name.c_str(), name == anim_tree_blend_animation)) anim_tree_blend_animation = name;
			}
			ImGui::EndCombo();
		}
	};
	bool use_1d = p_tree->is_blend_space_1d_active();
	if (ImGui::Checkbox("Activer le blend space 1D", &use_1d)) {
		p_tree->set_blend_space_1d_active(use_1d);
		if (use_1d) p_tree->set_blend_space_2d_active(false);
		_mark_modified();
	}
	ImGui::SameLine();
	bool use_2d = p_tree->is_blend_space_2d_active();
	if (ImGui::Checkbox("Activer le blend space 2D", &use_2d)) {
		p_tree->set_blend_space_2d_active(use_2d);
		if (use_2d) p_tree->set_blend_space_1d_active(false);
		_mark_modified();
	}
	float play_position_1d = p_tree->get_blend_position_1d();
	ImGui::SetNextItemWidth(ES(130));
	if (ImGui::InputFloat("Position de lecture 1D", &play_position_1d, 0.05f, 0.25f, "%.2f")) {
		if (std::isfinite(play_position_1d)) {
			p_tree->set_blend_position_1d(play_position_1d);
			_mark_modified();
		}
	}
	Vector2 play_position_2d = p_tree->get_blend_position_2d();
	ImGui::SetNextItemWidth(ES(130));
	if (ImGui::InputFloat2("Position de lecture 2D", &play_position_2d.x, "%.2f")) {
		if (std::isfinite(play_position_2d.x) && std::isfinite(play_position_2d.y)) {
			p_tree->set_blend_position_2d(play_position_2d);
			_mark_modified();
		}
	}
	ImGui::TextUnformatted("Samples 1D");
	const auto &samples_1d = p_tree->get_blend_space_1d().sample_list();
	for (size_t i = 0; i < samples_1d.size(); ++i) {
		const mex::BlendSample1D sample = samples_1d[i];
		ImGui::PushID((int)(10000 + i));
		ImGui::BulletText("%s  ·  %.2f", sample.animation.c_str(), sample.position);
		ImGui::SameLine();
		if (ImGui::SmallButton("Retirer")) {
			p_tree->remove_blend_space_sample_1d(sample.animation);
			_mark_modified();
			ImGui::PopID();
			break;
		}
		ImGui::PopID();
	}
	ImGui::SetNextItemWidth(ES(110));
	if (ImGui::InputFloat("Position du sample##blend1d", &anim_tree_blend_1d_position, 0.05f, 0.25f, "%.2f") && !std::isfinite(anim_tree_blend_1d_position)) anim_tree_blend_1d_position = 0.0f;
	ImGui::SameLine();
	choose_animation("Clip 1D##blend1d");
	ImGui::SameLine();
	ImGui::BeginDisabled(anim_tree_blend_animation.empty() || !std::isfinite(anim_tree_blend_1d_position));
	if (ImGui::SmallButton("Ajouter 1D")) {
		if (p_tree->add_blend_space_sample_1d(anim_tree_blend_1d_position, anim_tree_blend_animation)) _mark_modified();
	}
	ImGui::EndDisabled();

	ImGui::TextUnformatted("Samples 2D");
	const auto &samples_2d = p_tree->get_blend_space_2d().sample_list();
	for (size_t i = 0; i < samples_2d.size(); ++i) {
		const mex::BlendSample2D sample = samples_2d[i];
		ImGui::PushID((int)(20000 + i));
		ImGui::BulletText("%s  ·  (%.2f, %.2f)", sample.animation.c_str(), sample.x, sample.y);
		ImGui::SameLine();
		if (ImGui::SmallButton("Retirer")) {
			p_tree->remove_blend_space_sample_2d(sample.animation);
			_mark_modified();
			ImGui::PopID();
			break;
		}
		ImGui::PopID();
	}
	ImGui::SetNextItemWidth(ES(130));
	ImGui::InputFloat("X##blend2d", &anim_tree_blend_2d_x, 0.05f, 0.25f, "%.2f");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(ES(130));
	ImGui::InputFloat("Y##blend2d", &anim_tree_blend_2d_y, 0.05f, 0.25f, "%.2f");
	ImGui::SameLine();
	choose_animation("Clip 2D##blend2d");
	ImGui::SameLine();
	ImGui::BeginDisabled(anim_tree_blend_animation.empty() || !std::isfinite(anim_tree_blend_2d_x) || !std::isfinite(anim_tree_blend_2d_y));
	if (ImGui::SmallButton("Ajouter 2D")) {
		if (p_tree->add_blend_space_sample_2d(anim_tree_blend_2d_x, anim_tree_blend_2d_y, anim_tree_blend_animation)) _mark_modified();
	}
	ImGui::EndDisabled();
}

void EditorNode::_draw_animation_player_editor(AnimationPlayer *p_player) {
	Node *base = p_player->get_parent();
	Dictionary animations = p_player->get_animations();
	if (!p_player->has_animation(anim_current)) {
		anim_current = animations.is_empty() ? String() : animations.keys()[0].as_string();
		anim_time = 0;
		anim_selected_key = -1;
	}

	// --- Barre : choix de l'animation -------------------------------------------------
	ImGui::SetNextItemWidth(ES(170));
	if (ImGui::BeginCombo("##anim", anim_current.empty() ? "(aucune animation)" : anim_current.c_str())) {
		const Array names = animations.keys();
		for (const Variant &key : names.vec()) {
			const String name = key.as_string();
			if (ImGui::Selectable(name.c_str(), name == anim_current) && name != anim_current) {
				_anim_end_preview();
				anim_current = name;
				anim_time = 0;
				anim_selected_key = -1;
			}
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (ImGui::Button("Nouvelle...")) {
		anim_new_name = _unique_name(animations, "animation");
		ImGui::OpenPopup("##new_anim");
	}
	if (ImGui::BeginPopup("##new_anim")) {
		ImGui::TextUnformatted("Nom de l'animation :");
		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		const bool entered = ImGui::InputText("##name", &anim_new_name, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		const String name = str_strip(anim_new_name);
		const bool valid = !name.empty() && !animations.has(Variant(name));
		ImGui::BeginDisabled(!valid);
		if ((ImGui::Button("Créer") || entered) && valid) {
			_anim_end_preview();
			p_player->add_animation(name, 1.0f, false);
			anim_current = name;
			anim_time = 0;
			anim_selected_key = -1;
			_mark_modified();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::EndPopup();
	}
	if (anim_current.empty()) {
		EditorUI::hint("Créez une animation, puis ajoutez des pistes : chaque piste anime une propriété d'un nœud.");
		return;
	}
	ImGui::SameLine();
	if (ImGui::Button("Supprimer")) {
		_anim_end_preview();
		p_player->remove_animation(anim_current);
		if (p_player->get_autoplay() == anim_current) {
			p_player->set_autoplay(String());
		}
		anim_current.clear();
		_mark_modified();
		return;
	}
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("Durée (s)");
	ImGui::SameLine();
	float length = p_player->get_animation_length(anim_current);
	ImGui::SetNextItemWidth(ES(70));
	if (ImGui::DragFloat("##length", &length, 0.01f, 0.05f, 600.0f, "%.2f")) {
		p_player->set_animation_length(anim_current, Math::clamp(length, 0.05f, 600.0f));
		_mark_modified();
	}
	length = p_player->get_animation_length(anim_current);
	ImGui::SameLine();
	bool loop = p_player->get_animation_loop(anim_current);
	if (ImGui::Checkbox("Boucle", &loop)) {
		p_player->set_animation_loop(anim_current, loop);
		_mark_modified();
	}
	ImGui::SameLine();
	bool autoplay = p_player->get_autoplay() == anim_current;
	if (ImGui::Checkbox("Au démarrage", &autoplay)) {
		p_player->set_autoplay(autoplay ? anim_current : String());
		_mark_modified();
	}

	// --- Barre : lecture ---------------------------------------------------------------
	_draw_animation_key_tools(p_player);
	bool apply = false;
	if (ImGui::Button(anim_playing ? "Pause" : "Lire", ImVec2(ES(60), 0))) {
		anim_playing = !anim_playing;
		if (anim_playing && anim_time >= length) {
			anim_time = 0;
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("Début")) {
		anim_playing = false;
		anim_time = 0;
		apply = true;
	}
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("Temps");
	ImGui::SameLine();
	float time = (float)anim_time;
	ImGui::SetNextItemWidth(ES(70));
	if (ImGui::DragFloat("##time", &time, 0.01f, 0.0f, length, "%.2f")) {
		anim_time = Math::clamp(time, 0.0f, length);
		anim_playing = false;
		apply = true;
	}
    ImGui::SameLine();
    if (ImGui::SmallButton("Rejouer")) { anim_time=0; anim_playing=true; apply=true; }
    if (ImGui::SmallButton("-1 image")) { anim_time=std::max(0.0,anim_time-1.0/30); anim_playing=false; apply=true; }
    ImGui::SameLine();
    if (ImGui::SmallButton("+1 image")) { anim_time=std::min((double)length,anim_time+1.0/30); anim_playing=false; apply=true; }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ES(110));
    ImGui::SliderFloat("Vitesse##preview",&anim_preview_speed,.1f,3.0f);
	if (!anim_backup.empty()) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, EditorUI::col(palette.accent, 0.55f));
		if (ImGui::Button("Terminer l'aperçu")) {
			_anim_end_preview();
		}
		ImGui::PopStyleColor();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
			ImGui::SetTooltip("Pendant l'aperçu, les propriétés animées prennent la valeur de l'animation.\nElles retrouvent leur valeur d'origine à la fin de l'aperçu (et ne sont jamais enregistrées ainsi).");
		}
	}
	if (anim_playing) {
		anim_time += frame_delta * anim_preview_speed;
		if (anim_time >= length) {
			if (loop) {
				anim_time = std::fmod(anim_time, (double)length);
			} else {
				anim_time = length;
				anim_playing = false;
			}
		}
		apply = true;
	}
	anim_time = Math::clamp(anim_time, 0.0, (double)length);

    if (ImGui::CollapsingHeader("Marqueurs")) {
        ImGui::InputText("Nom du marqueur",&anim_marker_name);
        if (ImGui::Button("Ajouter au curseur") && p_player->set_animation_marker(anim_current,str_strip(anim_marker_name),(real_t)anim_time)) {
            anim_marker_name.clear(); _mark_modified();
        }
        Dictionary markers=p_player->get_animation_markers(anim_current);
        for (const auto &entry:markers.map()) {
            String name=entry.first.as_string(); float at=(float)entry.second.as_float();
            ImGui::PushID(name.c_str());
            if (ImGui::SmallButton("Aller")) { anim_time=at; anim_playing=false; apply=true; }
            ImGui::SameLine(); ImGui::Text("%s  %.3f s",name.c_str(),at); ImGui::SameLine();
            bool remove=ImGui::SmallButton("Retirer");
            ImGui::PopID();
            if (remove) { p_player->remove_animation_marker(anim_current,name); _mark_modified(); break; }
        }
    }
	// --- Ajout d'une piste -----------------------------------------------------------------
	if (base) {
		std::vector<String> paths;
		_collect_paths(base, base, paths);
		// Par défaut, la piste vise le nœud sélectionné dans l'arbre de scène.
		Node *selected = _get_selected();
		if (selected && selected->get_instance_id() != anim_last_selected) {
			anim_last_selected = selected->get_instance_id();
			if (selected != p_player && (selected == base || base->is_ancestor_of(selected))) {
				anim_track_node = selected == base ? String(".") : base->get_path_to(selected);
				anim_track_property.clear();
			}
		}
		if (std::find(paths.begin(), paths.end(), anim_track_node) == paths.end()) {
			anim_track_node = ".";
		}
		ImGui::SameLine(0, 12);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Nouvelle piste :");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ES(130));
		if (ImGui::BeginCombo("##track_node", anim_track_node == "." ? (base->get_name() + " (.)").c_str() : anim_track_node.c_str())) {
			for (const String &path : paths) {
				if (ImGui::Selectable(path == "." ? (base->get_name() + " (.)").c_str() : path.c_str(), path == anim_track_node)) {
					anim_track_node = path;
					anim_track_property.clear();
				}
			}
			ImGui::EndCombo();
		}
		Node *track_node = anim_track_node == "." ? base : base->get_node_or_null(anim_track_node);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ES(120));
		if (ImGui::BeginCombo("##track_property", anim_track_property.empty() ? "propriété..." : anim_track_property.c_str())) {
			if (track_node) {
				std::vector<PropertyInfo> list;
				track_node->get_property_list(&list);
				for (const PropertyInfo &pi : list) {
					if (_is_animatable(pi) && ImGui::Selectable(pi.name.c_str(), pi.name == anim_track_property)) {
						anim_track_property = pi.name;
					}
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(!track_node || anim_track_property.empty());
		if (ImGui::Button("Ajouter")) {
			const String track = anim_track_node + ":" + anim_track_property;
			p_player->track_insert_key(anim_current, track, (real_t)anim_time, track_node->get(anim_track_property));
			anim_selected_track = track;
			anim_selected_key = -1;
			_mark_modified();
		}
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
			ImGui::SetTooltip("Crée la piste et pose une première clé à l'instant courant,\navec la valeur actuelle de la propriété.");
		}
	}

	// Les pistes d'événements appellent une méthode à la lecture de l'animation.
	static String method_track_node = ".";
	static String method_track_method;
	static String method_track_argument;
	ImGui::Separator();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("Événement de méthode");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(ES(110));
	ImGui::InputText("Nœud##method_track_node", &method_track_node);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(ES(130));
	ImGui::InputText("Méthode##method_track_method", &method_track_method);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(ES(130));
	ImGui::InputText("Argument texte##method_track_argument", &method_track_argument);
	ImGui::SameLine();
	ImGui::BeginDisabled(method_track_method.empty() || method_track_node.empty());
	if (ImGui::Button("Ajouter événement")) {
		Array arguments;
		if (!method_track_argument.empty()) arguments.push_back(Variant(method_track_argument));
		p_player->track_insert_method_key(anim_current, method_track_node + ":" + method_track_method, (real_t)anim_time, arguments);
		_mark_modified();
	}
	ImGui::EndDisabled();

	// --- Pistes et images clés -------------------------------------------------------------------
	const float name_width = 250.0f;
	const float row_height = ImGui::GetFrameHeight();
	String remove_track;
	const float editor_height = row_height + 10.0f; // ligne de la clé sélectionnée
	ImGui::BeginChild("##tracks", ImVec2(0, -editor_height), ImGuiChildFlags_Borders);
	ImDrawList *draw_list = ImGui::GetWindowDrawList();
	const float timeline_width = std::max(60.0f, ImGui::GetContentRegionAvail().x - name_width - 12.0f);
	auto time_to_x = [&](float p_origin, double p_time) {
		return p_origin + 6.0f + (float)(p_time / length) * (timeline_width - 12.0f);
	};
	auto x_to_time = [&](float p_origin, float p_x) {
		// Le curseur s'aimante au centième de seconde.
		const double t = (double)((p_x - p_origin - 6.0f) / (timeline_width - 12.0f)) * length;
		return Math::clamp(std::round(t * 100.0) / 100.0, 0.0, (double)length);
	};

	// Règle graduée : cliquer ou glisser déplace le curseur de temps.
	{
		ImGui::Dummy(ImVec2(1, row_height));
		ImGui::SameLine(name_width + ImGui::GetStyle().ItemSpacing.x);
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##ruler", ImVec2(timeline_width, row_height));
		if (ImGui::IsItemActive()) {
			anim_time = x_to_time(origin.x, ImGui::GetIO().MousePos.x);
			anim_playing = false;
			apply = true;
		}
		draw_list->AddRectFilled(origin, ImVec2(origin.x + timeline_width, origin.y + row_height), EditorUI::u32(palette.bg_dark));
		// Pas des graduations : environ une tous les 60 pixels.
		const double steps[] = { 0.05, 0.1, 0.25, 0.5, 1, 2, 5, 10, 30, 60 };
		double step = 60;
		for (double s : steps) {
			if (s / length * (timeline_width - 12.0f) >= 55.0f) {
				step = s;
				break;
			}
		}
		for (double t = 0; t <= length + 0.0001; t += step) {
			const float x = time_to_x(origin.x, t);
			draw_list->AddLine(ImVec2(x, origin.y + row_height - 6), ImVec2(x, origin.y + row_height), EditorUI::u32(palette.text_dim));
			char label[32];
			snprintf(label, sizeof(label), step < 1 ? "%.2f" : "%.0f", t);
			draw_list->AddText(ImVec2(x + 3, origin.y + 1), EditorUI::u32(palette.text_dim), label);
		}
	}

	const Array tracks = p_player->get_track_list(anim_current);
	const Dictionary method_tracks = p_player->get_animations().get(Variant(anim_current), Variant(Dictionary())).as_dictionary()
			.get(Variant("method_tracks"), Variant(Dictionary())).as_dictionary();
	if (tracks.is_empty()) {
		EditorUI::hint("Aucune piste. Choisissez un nœud et une propriété ci-dessus, puis « Ajouter ».");
	}
	for (const Variant &track_name : tracks.vec()) {
		const String track = track_name.as_string();
		const size_t colon = track.rfind(':');
		const String path = track.substr(0, colon);
		const String property = track.substr(colon + 1);
		Node *node = !base ? nullptr : (path.empty() || path == ".") ? base : base->get_node_or_null(path);
		ImGui::PushID(track.c_str());

		// Colonne de gauche : nom de la piste, bouton « clé », suppression.
		const ImVec2 row_start = ImGui::GetCursorScreenPos();
		ImGui::BeginDisabled(!node);
		if (ImGui::Button("+ Clé")) {
			_anim_backup_property(node, property); // la valeur posée reste visible pendant l'aperçu
			p_player->track_insert_key(anim_current, track, (real_t)anim_time, node->get(property));
			anim_selected_track = track;
			anim_selected_key = -1;
			_mark_modified();
		}
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) {
			ImGui::SetTooltip(node ? "Pose une clé à l'instant courant avec la valeur actuelle de la propriété." : "Nœud introuvable : la piste est ignorée.");
		}
		ImGui::SameLine();
		if (ImGui::Button("x")) {
			remove_track = track;
		}
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
			ImGui::SetTooltip("Supprimer la piste");
		}
		ImGui::SameLine();
		{
			const ImVec2 text_pos = ImGui::GetCursorScreenPos();
			ImGui::PushClipRect(text_pos, ImVec2(row_start.x + name_width - 4, text_pos.y + row_height), true);
			ImGui::AlignTextToFramePadding();
			if (node) {
				ImGui::Text("%s : %s", path == "." ? base->get_name().c_str() : path.c_str(), property.c_str());
			} else {
				ImGui::TextColored(EditorUI::col(palette.error), "%s : %s", path.c_str(), property.c_str());
			}
			ImGui::PopClipRect();
		}
		ImGui::SameLine(name_width + ImGui::GetStyle().ItemSpacing.x);

		// Bande de temps avec les clés.
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##strip", ImVec2(timeline_width, row_height));
		const bool strip_clicked = ImGui::IsItemClicked();
		const bool strip_active = ImGui::IsItemActive();
		const bool strip_hovered = ImGui::IsItemHovered();
		draw_list->AddRectFilled(origin, ImVec2(origin.x + timeline_width, origin.y + row_height - 2), EditorUI::u32(palette.frame));
		const int key_count = p_player->track_get_key_count(anim_current, track);
		const float mouse_x = ImGui::GetIO().MousePos.x;
		int hovered_key = -1;
		for (int i = 0; i < key_count; i++) {
			const float x = time_to_x(origin.x, p_player->track_get_key_time(anim_current, track, i));
			if (strip_hovered && std::fabs(mouse_x - x) <= 6.0f) {
				hovered_key = i;
			}
		}
		if (strip_clicked) {
			// Clic sur une clé : sélection (puis glisser pour la déplacer) ; ailleurs : curseur de temps.
			anim_drag_key = hovered_key >= 0;
			if (hovered_key >= 0) {
				anim_selected_track = track;
				anim_selected_key = hovered_key;
				anim_time = p_player->track_get_key_time(anim_current, track, hovered_key);
			} else {
				anim_time = x_to_time(origin.x, mouse_x);
			}
			anim_playing = false;
			apply = true;
		} else if (strip_active) {
			if (!anim_drag_key) {
				anim_time = x_to_time(origin.x, mouse_x);
				apply = true;
			} else if (anim_selected_track == track && anim_selected_key >= 0 && anim_selected_key < key_count && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3.0f)) {
				const Variant value = p_player->track_get_key_value(anim_current, track, anim_selected_key);
				const real_t new_time = (real_t)(std::round(x_to_time(origin.x, mouse_x) * 100.0) / 100.0);
				// Une clé ne peut pas en écraser une autre en passant dessus.
				bool occupied = false;
				for (int i = 0; i < key_count; i++) {
					if (i != anim_selected_key && std::fabs(p_player->track_get_key_time(anim_current, track, i) - new_time) < 0.0005f) {
						occupied = true;
					}
				}
				if (!occupied && std::fabs(new_time - p_player->track_get_key_time(anim_current, track, anim_selected_key)) > 0.0001f) {
					p_player->track_remove_key(anim_current, track, anim_selected_key);
					p_player->track_insert_key(anim_current, track, new_time, value);
					anim_selected_key = -1;
					for (int i = 0; i < p_player->track_get_key_count(anim_current, track); i++) {
						if (std::fabs(p_player->track_get_key_time(anim_current, track, i) - new_time) < 0.0005f) {
							anim_selected_key = i;
						}
					}
					anim_time = new_time;
					apply = true;
					_mark_modified();
				}
			}
			anim_playing = false;
		}
		for (int i = 0; i < p_player->track_get_key_count(anim_current, track); i++) {
			const float x = time_to_x(origin.x, p_player->track_get_key_time(anim_current, track, i));
			const float y = origin.y + (row_height - 2) * 0.5f;
			const bool is_selected = anim_selected_track == track && anim_selected_key == i;
			const ImU32 color = is_selected ? EditorUI::u32(palette.accent) : (i == hovered_key ? EditorUI::u32(palette.text) : EditorUI::u32(palette.info));
			draw_list->AddQuadFilled(ImVec2(x, y - 6), ImVec2(x + 6, y), ImVec2(x, y + 6), ImVec2(x - 6, y), color);
		}
		// Curseur de temps.
		const float cursor_x = time_to_x(origin.x, anim_time);
		draw_list->AddLine(ImVec2(cursor_x, origin.y - 2), ImVec2(cursor_x, origin.y + row_height), IM_COL32(255, 90, 90, 255), 1.5f);
		ImGui::PopID();
	}
	for (const auto &entry : method_tracks.map()) {
		const String track = entry.first.as_string();
		const Array keys = entry.second.as_array();
		ImGui::PushID(track.c_str());
		ImGui::AlignTextToFramePadding();
		ImGui::Text("Méthode : %s", track.c_str());
		ImGui::SameLine(name_width + ImGui::GetStyle().ItemSpacing.x);
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##method_strip", ImVec2(timeline_width, row_height));
		if (ImGui::IsItemActive()) {
			anim_time = x_to_time(origin.x, ImGui::GetIO().MousePos.x);
			anim_playing = false;
			apply = true;
		}
		draw_list->AddRectFilled(origin, ImVec2(origin.x + timeline_width, origin.y + row_height - 2), EditorUI::u32(palette.frame));
		for (int i = 0; i + 1 < keys.size(); i += 2) {
			const float x = time_to_x(origin.x, keys[i].as_float());
			const float y = origin.y + (row_height - 2) * 0.5f;
			draw_list->AddCircleFilled(ImVec2(x, y), 5.0f, EditorUI::u32(palette.warning));
		}
		const float cursor_x = time_to_x(origin.x, anim_time);
		draw_list->AddLine(ImVec2(cursor_x, origin.y - 2), ImVec2(cursor_x, origin.y + row_height), IM_COL32(255, 90, 90, 255), 1.5f);
		ImGui::PopID();
	}
	ImGui::EndChild();

	if (anim_selected_key < 0) {
		ImGui::AlignTextToFramePadding();
		EditorUI::hint("Cliquez sur une clé pour la modifier, glissez-la pour la déplacer. Cliquez sur la règle pour déplacer le curseur de temps.");
	}
	if (!remove_track.empty()) {
		_anim_end_preview();
		p_player->remove_track(anim_current, remove_track);
		anim_selected_key = -1;
		_mark_modified();
	}

	// --- Clé sélectionnée ---------------------------------------------------------------------------
	if (anim_selected_key >= 0) {
		const int key_count = p_player->track_get_key_count(anim_current, anim_selected_track);
		if (anim_selected_key >= key_count) {
			anim_selected_key = -1;
		} else {
			const String track = anim_selected_track;
			const size_t colon = track.rfind(':');
			const String path = track.substr(0, colon);
			const String property = track.substr(colon + 1);
			Node *node = !base ? nullptr : (path.empty() || path == ".") ? base : base->get_node_or_null(path);
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Clé %d de « %s »   Temps", anim_selected_key + 1, track.c_str());
			ImGui::SameLine();
			float key_time = p_player->track_get_key_time(anim_current, track, anim_selected_key);
			Variant value = p_player->track_get_key_value(anim_current, track, anim_selected_key);
			ImGui::SetNextItemWidth(ES(70));
			if (ImGui::DragFloat("##key_time", &key_time, 0.01f, 0.0f, length, "%.2f")) {
				key_time = Math::clamp(key_time, 0.0f, length);
				p_player->track_remove_key(anim_current, track, anim_selected_key);
				p_player->track_insert_key(anim_current, track, key_time, value);
				for (int i = 0; i < p_player->track_get_key_count(anim_current, track); i++) {
					if (std::fabs(p_player->track_get_key_time(anim_current, track, i) - key_time) < 0.0005f) {
						anim_selected_key = i;
					}
				}
				anim_time = key_time;
				apply = true;
				_mark_modified();
			}
			ImGui::SameLine();
			ImGui::TextUnformatted("Valeur");
			ImGui::SameLine();
			PropertyInfo info(value.get_type(), property);
			if (node) {
				std::vector<PropertyInfo> list;
				node->get_property_list(&list);
				for (const PropertyInfo &pi : list) {
					if (pi.name == property && !(pi.usage & (PROPERTY_USAGE_CATEGORY | PROPERTY_USAGE_GROUP))) {
						info = pi;
						break;
					}
				}
			}
			ImGui::PushID("key_value");
			ImGui::SetNextItemWidth(ES(240));
			if (_edit_property(node ? (Object *)node : (Object *)p_player, info, value)) {
				p_player->track_insert_key(anim_current, track, key_time, value);
				apply = true;
				_mark_modified();
			}
			ImGui::PopID();
            if (ImGui::SmallButton("Copier la cle")) {
                anim_key_clipboard=value; anim_has_key_clipboard=true;
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(!anim_has_key_clipboard);
            if (ImGui::SmallButton("Coller au curseur")) {
                p_player->track_insert_key(anim_current,track,(real_t)anim_time,anim_key_clipboard);
                apply=true; _mark_modified();
            }
            ImGui::EndDisabled();
            if (ImGui::CollapsingHeader("Courbe de la piste")) {
                Array rows = p_player->get_track_curve(anim_current, track);
                std::vector<mex::AnimationCurve::Key> keys;
                for (const Variant &v : rows.vec()) {
                    const Array row = v.as_array();
                    if (row.size() == 4) keys.push_back({row[0].as_float(), (real_t)row[1].as_float(), (real_t)row[2].as_float(), (real_t)row[3].as_float()});
                }
                if (keys.empty()) keys = {{0,0,1,1},{1,1,1,1}};
                mex::AnimationCurve curve;
                if (curve.set_keys(keys)) {
                    float samples[65];
                    for (int i = 0; i < 65; ++i) samples[i] = curve.sample(i / 64.0);
                    ImGui::PlotLines("##curve", samples, 65, 0, nullptr, 0.0f, 1.0f, ImVec2(-1, ES(100)));
                }
                bool changed = false;
                int remove = -1;
                for (int i = 0; i < (int)keys.size(); ++i) {
                    ImGui::PushID(i);
                    auto &k = keys[i];
                    if (i > 0 && i + 1 < (int)keys.size()) {
                        float time = (float)k.time;
                        const float lo = (float)keys[i-1].time + 0.0001f;
                        const float hi = (float)keys[i+1].time - 0.0001f;
                        if (lo < hi && ImGui::DragFloat("Temps", &time, 0.005f, lo, hi)) { k.time = time; changed = true; }
                        changed |= ImGui::DragFloat("Valeur", &k.value, 0.01f);
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Retirer")) remove = i;
                    }
                    changed |= ImGui::DragFloat("Tangente entrante", &k.in_tangent, 0.05f);
                    changed |= ImGui::DragFloat("Tangente sortante", &k.out_tangent, 0.05f);
                    ImGui::PopID();
                }
                if (remove >= 0) { keys.erase(keys.begin() + remove); changed = true; }
                if (ImGui::Button("Ajouter un point") && keys.size() >= 2) {
                    size_t best = 0;
                    for (size_t i = 1; i + 1 < keys.size(); ++i)
                        if (keys[i+1].time - keys[i].time > keys[best+1].time - keys[best].time) best = i;
                    if (keys[best+1].time - keys[best].time > 0.0002) {
                        const double t = (keys[best].time + keys[best+1].time) * 0.5;
                        keys.insert(keys.begin() + best + 1, {t, curve.sample(t), 1, 1});
                        changed = true;
                    }
                }
                if (changed) {
                    Array updated;
                    for (const auto &k : keys) {
                        Array row;
                        row.push_back(Variant(k.time)); row.push_back(Variant(k.value));
                        row.push_back(Variant(k.in_tangent)); row.push_back(Variant(k.out_tangent));
                        updated.push_back(Variant(row));
                    }
                    if (p_player->set_track_curve(anim_current, track, updated)) { apply = true; _mark_modified(); }
                }
                ImGui::SameLine();
                if (ImGui::Button("Reinitialiser la courbe")) {
                    p_player->set_track_curve(anim_current, track, Array());
                    apply = true; _mark_modified();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Supprimer la clé")) {
				p_player->track_remove_key(anim_current, track, anim_selected_key);
				anim_selected_key = -1;
				apply = true;
				_mark_modified();
			}
		}
	}

	if (apply) {
		_anim_preview_apply(p_player);
	}
}



