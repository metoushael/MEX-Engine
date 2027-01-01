#include "editor/editor_node.h"
#include "scene/animation/animation_player.h"
#include "scene/animation/animation_curve.h"
#include "core/string/ustring.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>

void EditorNode::_draw_animation_key_tools(AnimationPlayer *player) {
    String identity=itos((int64_t)player->get_instance_id())+":"+anim_current;
    if (anim_multi_target!=identity) {
        anim_multi_target=identity; anim_multi_keys=Dictionary(); anim_curve_track.clear(); anim_curve_handle=-1;
    }
    Array tracks=player->get_track_list(anim_current);
    if (ImGui::CollapsingHeader("Selection multiple et courbes")) {
        ImGui::BeginChild("##key_selection",ImVec2(0,150),true);
        for (const Variant &v:tracks.vec()) {
            String track=v.as_string(); ImGui::PushID(track.c_str());
            if (ImGui::TreeNode(track.c_str())) {
                Array selected=anim_multi_keys.get(Variant(track),Variant(Array())).as_array().duplicate();
                if (ImGui::SmallButton("Toutes")) {
                    selected=Array();
                    for (int i=0;i<player->track_get_key_count(anim_current,track);++i)
                        selected.push_back(Variant(player->track_get_key_time(anim_current,track,i)));
                    anim_multi_keys[Variant(track)]=Variant(selected);
                }
                for (int i=0;i<player->track_get_key_count(anim_current,track);++i) {
                    float time=player->track_get_key_time(anim_current,track,i);
                    bool on=selected.has(Variant(time));
                    ImGui::PushID(i);
                    if (ImGui::Checkbox("##selected",&on)) {
                        if (on) selected.push_back(Variant(time)); else selected.erase(Variant(time));
                        anim_multi_keys[Variant(track)]=Variant(selected);
                    }
                    ImGui::SameLine(); ImGui::Text("%.3f s",time); ImGui::PopID();
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::DragFloat("Decalage des cles",&anim_key_offset,.01f);
        for (int op=0;op<3;++op) {
            if (op) ImGui::SameLine();
            const char *labels[]={"Deplacer selection","Dupliquer selection","Supprimer selection"};
            if (ImGui::Button(labels[op])) {
                auto mode=op==0?AnimationPlayer::KeyEdit::Move:op==1?AnimationPlayer::KeyEdit::Copy:AnimationPlayer::KeyEdit::Delete;
                if (player->edit_keys(anim_current,anim_multi_keys,anim_key_offset,mode)) {
                    anim_multi_keys=Dictionary(); _mark_modified();
                } else anim_pose_error="Decalage hors plage ou collision de cles.";
            }
        }
        if (!anim_pose_error.empty()) ImGui::TextWrapped("%s",anim_pose_error.c_str());
        if (ImGui::BeginCombo("Courbe de piste",anim_curve_track.empty()?"(choisir)":anim_curve_track.c_str())) {
            for (const Variant &v:tracks.vec()) {
                String track=v.as_string();
                if (ImGui::Selectable(track.c_str(),track==anim_curve_track)) { anim_curve_track=track; anim_curve_handle=-1; }
            }
            ImGui::EndCombo();
        }
        if (!anim_curve_track.empty()) {
            Array rows=player->get_track_curve(anim_current,anim_curve_track);
            std::vector<mex::AnimationCurve::Key> keys;
            for (const Variant &v:rows.vec()) {
                Array r=v.as_array(); if (r.size()==4)
                    keys.push_back({r[0].as_float(),(float)r[1].as_float(),(float)r[2].as_float(),(float)r[3].as_float()});
            }
            if (keys.empty()) keys={{0,0,1,1},{1,1,1,1}};
            ImVec2 origin=ImGui::GetCursorScreenPos(), size(std::max(100.f,ImGui::GetContentRegionAvail().x),180);
            ImGui::InvisibleButton("##curve_canvas",size);
            auto *draw=ImGui::GetWindowDrawList();
            auto screen=[&](double t,double y) { return ImVec2(origin.x+(float)t*size.x,origin.y+size.y*(float)((1.25-y)/1.5)); };
            draw->AddRectFilled(origin,ImVec2(origin.x+size.x,origin.y+size.y),IM_COL32(35,39,48,255));
            mex::AnimationCurve curve;
            if (curve.set_keys(keys)) {
                ImVec2 last=screen(0,curve.sample(0));
                for (int i=1;i<=100;++i) {
                    ImVec2 p=screen(i/100.,curve.sample(i/100.)); draw->AddLine(last,p,IM_COL32(90,185,240,255),2); last=p;
                }
            }
            int hovered=-1; float best=10;
            auto &io=ImGui::GetIO();
            for (int i=0;i<(int)keys.size();++i) {
                auto &k=keys[i]; ImVec2 p=screen(k.time,k.value);
                for (int h=0;h<3;++h) {
                    if ((h==1 && i==0)||(h==2 && i+1==(int)keys.size())) continue;
                    double dx=h==1?-.08:h==2?.08:0;
                    ImVec2 handle=screen(k.time+dx,k.value+dx*(h==1?k.in_tangent:k.out_tangent));
                    if (h) draw->AddLine(p,handle,IM_COL32(160,160,170,220));
                    draw->AddCircleFilled(handle,h?3:5,IM_COL32(245,195,95,255));
                    float d=std::hypot(handle.x-io.MousePos.x,handle.y-io.MousePos.y);
                    if (d<best) { best=d; hovered=i*3+h; }
                }
            }
            if (ImGui::IsItemClicked()) anim_curve_handle=hovered;
            if (ImGui::IsItemActive() && anim_curve_handle>=0) {
                int i=anim_curve_handle/3,h=anim_curve_handle%3;
                if (i<(int)keys.size()) {
                    auto &k=keys[i];
                    double x=(io.MousePos.x-origin.x)/size.x;
                    float y=1.25f-(io.MousePos.y-origin.y)/size.y*1.5f;
                    if (!h && i>0 && i+1<(int)keys.size()) {
                        k.time=std::clamp(x,keys[i-1].time+.0001,keys[i+1].time-.0001); k.value=y;
                    } else if (h) {
                        double dx=h==1?-.08:.08;
                        float tangent=(float)((y-k.value)/dx);
                        if (h==1) k.in_tangent=tangent; else k.out_tangent=tangent;
                    }
                    Array updated;
                    for (const auto &key:keys) {
                        Array r; r.push_back(Variant(key.time)); r.push_back(Variant(key.value));
                        r.push_back(Variant(key.in_tangent)); r.push_back(Variant(key.out_tangent)); updated.push_back(Variant(r));
                    }
                    if (player->set_track_curve(anim_current,anim_curve_track,updated)) _mark_modified();
                }
            }
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) anim_curve_handle=-1;
            if (ImGui::Button("Ajouter point de courbe")) {
                double t=(keys[0].time+keys[1].time)*.5;
                keys.insert(keys.begin()+1,{t,curve.sample(t),1,1});
                Array updated;
                for (const auto &key:keys) {
                    Array r; r.push_back(Variant(key.time)); r.push_back(Variant(key.value));
                    r.push_back(Variant(key.in_tangent)); r.push_back(Variant(key.out_tangent)); updated.push_back(Variant(r));
                }
                if (player->set_track_curve(anim_current,anim_curve_track,updated)) _mark_modified();
            }
        }
    }
}
