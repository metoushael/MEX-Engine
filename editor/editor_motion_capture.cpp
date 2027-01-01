#include "editor/editor_node.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/3d/skeleton_retargeter_3d.h"
#include "scene/animation/bvh_motion.h"
#include "scene/animation/animation_player.h"
#include "scene/animation/animation_tree.h"
#include "scene/2d/animated_sprite_2d.h"
#include "core/io/file_access.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"
#include <filesystem>
#include <sstream>
#include <cmath>
#include <algorithm>

namespace {
void collect_rigs(Node *node,std::vector<Skeleton3D *> &out) {
    if (!node) return;
    if (auto *rig=Object::cast_to<Skeleton3D>(node)) out.push_back(rig);
    for (Node *child:node->get_children_vector()) collect_rigs(child,out);
}
Node *first_animation_node(Node *node) {
    if (!node) return nullptr;
    if (Object::cast_to<AnimationPlayer>(node) || Object::cast_to<AnimationTree>(node) ||
        Object::cast_to<AnimatedSprite2D>(node) || Object::cast_to<Skeleton3D>(node)) return node;
    for (Node *child:node->get_children_vector()) if (Node *found=first_animation_node(child)) return found;
    return nullptr;
}
}
void EditorNode::_open_animation_studio(bool motion) {
    Node *selected=_get_selected();
    if (!motion && !(Object::cast_to<Skeleton3D>(selected) || Object::cast_to<AnimationPlayer>(selected) ||
            Object::cast_to<AnimationTree>(selected) || Object::cast_to<AnimatedSprite2D>(selected))) {
        selected=first_animation_node(scene_root);
        if (!selected) { print_warning("Ajoutez un noeud d'animation pour ouvrir Studio."); return; }
    }
    if (motion) {
        if (!Object::cast_to<Skeleton3D>(selected)) {
            std::vector<Skeleton3D *> rigs; collect_rigs(scene_root,rigs);
            if (rigs.empty()) {
                if (motion) { print_warning("Ajoutez un Skeleton3D pour ouvrir Motion Capture."); return; }
                return;
            }
            selected=rigs.front();
        }
    }
    _select(selected); animation_workspace_open=true; focus_animation=true; motion_tab_requested=motion;
}
void EditorNode::_draw_motion_capture(Skeleton3D *skeleton) {
    auto *preview=Object::cast_to<Skeleton3D>(_anim_preview_node(skeleton));
    ImGui::TextUnformatted("MEX Motion Capture Studio");
    if (ImGui::CollapsingHeader("Capteurs SDL")) {
        if (ImGui::Button("Initialiser les capteurs")) {
            if (!imu_provider.start()) motion_status="Initialisation SDL impossible.";
            else {
                motion_rig_id=skeleton->get_instance_id();
                imu_provider.set_base_pose(skeleton->get_rest_pose());
            }
        }
        int count=imu_provider.device_count();
        ImGui::Text("Peripheriques detectes : %d",count);
        if (count>0) {
            imu_device=std::clamp(imu_device,0,count-1);
            if (ImGui::BeginCombo("Controleur",imu_provider.device_name(imu_device).c_str())) {
                for (int i=0;i<count;++i) {
                    String n=imu_provider.device_name(i);
                    if (!n.empty() && ImGui::Selectable(n.c_str(),i==imu_device)) imu_device=i;
                }
                ImGui::EndCombo();
            }
            if (skeleton->get_bone_count()>0) {
                imu_bone=std::clamp(imu_bone,0,skeleton->get_bone_count()-1);
                if (ImGui::BeginCombo("Os du capteur",skeleton->get_bone_name(imu_bone).c_str())) {
                    for (int i=0;i<skeleton->get_bone_count();++i)
                        if (ImGui::Selectable(skeleton->get_bone_name(i).c_str(),i==imu_bone)) imu_bone=i;
                    ImGui::EndCombo();
                }
                if (ImGui::Button("Associer le gyroscope"))
                    motion_status=imu_provider.bind_device(imu_device,imu_bone)?"Capteur associe.":"Capteur absent, deja associe ou sans gyroscope.";
            }
        }
        if (ImGui::Button("Calibrer la pose neutre")) imu_provider.calibrate();
        ImGui::SameLine();
        if (ImGui::Button("Effacer les associations")) { imu_live=false; imu_provider.clear_bindings(); }
        if (ImGui::Checkbox("Apercu des capteurs",&imu_live)) {
            motion_rig_id=skeleton->get_instance_id(); anim_rig_pose_edit=true; anim_playing=false;
            if (!imu_live) anim_preview_dirty=true;
        }
        if (ImGui::Button("Fermer les capteurs")) { imu_live=false; imu_provider.stop(); anim_preview_dirty=true; }
        ImGui::TextDisabled("Orientation gyroscopique uniquement. Calibrer avec les capteurs immobiles.");
    }
    static float import_scale=.01f;
    ImGui::DragFloat("Unites BVH", &import_scale, .001f, .000001f, 1000, "%.6f");
    ImGui::BeginDisabled(skeleton->get_bone_count()!=0);
    if (ImGui::Button("Importer BVH dans ce squelette vide")) {
        ObjectID id=skeleton->get_instance_id();
        float scale=import_scale;
        _open_file_dialog("Importer un mouvement BVH", {"bvh"}, false, [this,id,scale](const String &path) {
            auto *rig=Object::cast_to<Skeleton3D>(ObjectDB::get_instance(id));
            if (!rig || !_is_editable(rig) || rig->get_bone_count()!=0) return;
            Error err=OK;
            String source=FileAccess::get_file_as_string(path,&err);
            if (err!=OK) { motion_status="Lecture du fichier impossible."; return; }
            std::istringstream input(source);
            mex::BVHMotion motion; String error;
            String name=std::filesystem::path(path).stem().string();
            if (!mex::read_bvh(input,name,scale,motion,error)) { motion_status=error; return; }
            Array data; Dictionary clips; mex::bvh_native_data(motion,data,clips);
            if (!rig->set_rig_data(data) || !rig->set_authored_clips(clips)) {
                rig->clear_bones(); motion_status="Conversion du squelette impossible."; return;
            }
            anim_current=name; anim_time=0; anim_playing=false; anim_rig_pose_edit=false;
            motion_status="Mouvement BVH importe dans le squelette.";
            _mark_modified();
        });
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("Pour un personnage existant, importer dans un squelette source puis utiliser le retargeter.");
    ImGui::Separator();
    ImGui::InputText("Nom de capture",&motion_clip_name);
    ImGui::SliderFloat("Frequence cible (Hz)",&motion_sample_rate,1,240,"%.0f");
    ImGui::BeginDisabled(!preview || skeleton->get_bone_count()==0 || motion_recorder.is_recording());
    if (ImGui::Button("Demarrer la capture")) {
        motion_recorder.start(motion_sample_rate);
        motion_rig_id=skeleton->get_instance_id();
        motion_status="Capture de la pose de l'apercu en cours.";
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!motion_recorder.is_recording());
    if (ImGui::Button(motion_recorder.is_paused()?"Reprendre":"Pause"))
        motion_recorder.pause(!motion_recorder.is_paused());
    ImGui::SameLine();
    if (ImGui::Button("Arreter")) { motion_recorder.stop(); motion_status="Capture arretee."; }
    ImGui::EndDisabled();
    ImGui::Text("Echantillons : %d",(int)motion_recorder.frame_count());
    ImGui::BeginDisabled(motion_recorder.is_recording() || !motion_recorder.frame_count());
    if (ImGui::Button("Enregistrer comme clip")) {
        if (motion_rig_id==skeleton->get_instance_id() && motion_recorder.save_clip(*skeleton,motion_clip_name)) {
            anim_current=motion_clip_name; anim_time=0; anim_playing=false;
            motion_status="Clip ajoute au squelette."; _mark_modified();
        } else motion_status="Enregistrement impossible. Verifier le nom et le squelette.";
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("%s",motion_status.c_str());
    ImGui::TextDisabled("La capture lit les poses locales de l'apercu. Aucun dispositif camera n'est connecte.");
    if (ImGui::CollapsingHeader("Edition de mouvement")) {
        static String source_clip, destination="Mouvement_edite";
        static ObjectID last_rig=0;
        static float begin=0,end=1,speed=1,rate=30;
        static bool reverse=false,smooth=false;
        if (last_rig!=skeleton->get_instance_id()) {
            last_rig=skeleton->get_instance_id(); source_clip=anim_current;
            begin=0; end=skeleton->get_animation_length(source_clip);
        }
        if (ImGui::BeginCombo("Clip a modifier",source_clip.empty()?"(aucun)":source_clip.c_str())) {
            Array available=skeleton->get_animation_list();
            for (const Variant &v:available.vec()) {
                String n=v.as_string();
                if (ImGui::Selectable(n.c_str(),n==source_clip)) {
                    source_clip=n; begin=0; end=skeleton->get_animation_length(n);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::InputText("Nouveau clip",&destination);
        ImGui::DragFloat("Entree",&begin,.01f,0,std::max(0.f,skeleton->get_animation_length(source_clip)));
        ImGui::DragFloat("Sortie",&end,.01f,0,std::max(0.f,skeleton->get_animation_length(source_clip)));
        ImGui::DragFloat("Vitesse du mouvement",&speed,.01f,.01f,10);
        ImGui::SliderFloat("Frequence de sortie",&rate,1,240,"%.0f Hz");
        ImGui::Checkbox("Inverser",&reverse); ImGui::SameLine(); ImGui::Checkbox("Lisser",&smooth);
        if (ImGui::Button("Creer le clip retime")) {
            if (mex::bake_motion_edit(*skeleton,source_clip,destination,begin,end,speed,reverse,rate,smooth)) {
                anim_current=destination; anim_time=0; anim_playing=false; _mark_modified();
                motion_status="Clip retime cree.";
            } else motion_status="Plage, nom ou taille du clip invalide.";
        }
    }
    ImGui::Separator();
    ImGui::TextUnformatted("Retargeting");
    if (motion_target_id!=skeleton->get_instance_id()) {
        motion_target_id=skeleton->get_instance_id(); motion_source_id=0;
        motion_bone_map=Dictionary(); motion_corrections=Dictionary(); motion_retarget_preview=false;
    }
    std::vector<Skeleton3D *> rigs; collect_rigs(scene_root,rigs);
    auto *source=Object::cast_to<Skeleton3D>(ObjectDB::get_instance(motion_source_id));
    String label=source?source->get_name():String("(choisir la source)");
    if (ImGui::BeginCombo("Squelette source",label.c_str())) {
        for (auto *rig:rigs) if (rig!=skeleton) {
            String path=scene_root->get_path_to(rig);
            if (ImGui::Selectable(path.c_str(),source==rig)) {
                source=rig; motion_source_id=rig->get_instance_id();
                motion_bone_map=SkeletonRetargeter3D::match_bone_names(*rig,*skeleton);
                motion_corrections=Dictionary(); motion_retarget_time=0; motion_source_clip.clear();
                motion_retarget_preview=false;
            }
        }
        ImGui::EndCombo();
    }
    if (!source || source==skeleton) return;
    if (ImGui::Button("Associer les noms identiques"))
        motion_bone_map=SkeletonRetargeter3D::match_bone_names(*source,*skeleton);
    ImGui::BeginChild("##bone_mapping",ImVec2(0,180),true);
    for (int i=0;i<source->get_bone_count();++i) {
        String from=source->get_bone_name(i);
        String to=motion_bone_map.get(Variant(from),Variant(from)).as_string();
        ImGui::PushID(i);
        if (ImGui::BeginCombo(from.c_str(),to.c_str())) {
            for (int j=0;j<skeleton->get_bone_count();++j) {
                String n=skeleton->get_bone_name(j);
                if (ImGui::Selectable(n.c_str(),n==to)) motion_bone_map[Variant(from)]=Variant(n);
            }
            ImGui::EndCombo();
        }
        Vector3 correction=motion_corrections.get(Variant(from),Variant(Vector3())).as_vector3()*57.2957795f;
        if (ImGui::DragFloat3("Correction locale (deg)",&correction.x,.5f))
            motion_corrections[Variant(from)]=Variant(correction*.0174532925f);
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::Checkbox("Adapter les translations aux longueurs",&motion_scale_translation);
    if (ImGui::Checkbox("Apercu du transfert",&motion_retarget_preview)) {
        anim_rig_pose_edit=true; anim_playing=false;
        if (!motion_retarget_preview) anim_preview_dirty=true;
    }
    Array clips=source->get_animation_list();
    if (ImGui::BeginCombo("Clip source",motion_source_clip.empty()?"(pose courante)":motion_source_clip.c_str())) {
        if (ImGui::Selectable("Pose courante",motion_source_clip.empty())) motion_source_clip.clear();
        for (const Variant &v:clips.vec()) {
            String n=v.as_string();
            if (ImGui::Selectable(n.c_str(),n==motion_source_clip)) { motion_source_clip=n; motion_retarget_time=0; }
        }
        ImGui::EndCombo();
    }
    ImGui::Checkbox("Lire la source",&motion_retarget_play);
    if (source->has_animation(motion_source_clip)) {
        float len=source->get_animation_length(motion_source_clip), t=(float)motion_retarget_time;
        if (ImGui::SliderFloat("Temps source",&t,0,len)) motion_retarget_time=t;
        if (motion_retarget_preview && motion_retarget_play && len>0)
            motion_retarget_time=std::fmod(motion_retarget_time+frame_delta,len);
    }
    if (motion_retarget_preview) {
        auto *a=Object::cast_to<Skeleton3D>(_anim_preview_node(source));
        auto *b=Object::cast_to<Skeleton3D>(_anim_preview_node(skeleton));
        if (a && b) {
            if (a->has_animation(motion_source_clip)) {
                if (a->get_current_animation()!=motion_source_clip) { a->play(motion_source_clip); a->stop(); }
                a->seek(motion_retarget_time);
            }
            b->reset_bone_poses();
            SkeletonRetargeter3D::transfer_pose(*a,*b,motion_bone_map,motion_corrections,true,true,false,motion_scale_translation);
        }
    }
    if (ImGui::Button("Creer le noeud de retargeting") && scene_root && _is_editable(skeleton)) {
        auto *node=Object::cast_to<SkeletonRetargeter3D>(_create_node("SkeletonRetargeter3D",scene_root));
        if (node) {
            node->set_source_path(node->get_path_to(source)); node->set_target_path(node->get_path_to(skeleton));
            node->set_bone_mappings(motion_bone_map); node->set_rotation_corrections(motion_corrections);
            node->set_scale_translation(motion_scale_translation);
            motion_retarget_preview=false; _mark_modified();
        }
    }
}
