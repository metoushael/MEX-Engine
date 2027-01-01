#include "editor/editor_node.h"
#include "scene/resources/packed_scene.h"
#include "scene/3d/audio_stream_player_3d.h"
#include "scene/3d/audio_zone_3d.h"
#include "servers/audio_server.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
#include <cmath>
#include <array>

namespace {
Ref<AudioStream> load_studio_stream(const String &path,bool disk) {
    if (disk) {
        Ref<AudioStreamWAV> stream; stream.instantiate();
        if (!stream->load_streaming_from_file(path)) return {};
        return stream;
    }
    return Object::cast_to<AudioStream>(ResourceLoader::load(path).ptr());
}
void collect_audio_nodes(Node *node,std::vector<Node *> &out) {
    if (!node) return;
    if (Object::cast_to<AudioStreamPlayer3D>(node) || Object::cast_to<AudioListener3D>(node) || Object::cast_to<AudioZone3D>(node)) out.push_back(node);
    for (Node *child:node->get_children_vector()) collect_audio_nodes(child,out);
}
Dictionary new_track(int index) {
    Dictionary d; d[Variant("name")]=Variant("Piste "+itos(index+1));
    d[Variant("bus")]=Variant("Master"); d[Variant("volume_db")]=Variant(0.f);
    d[Variant("pan")]=Variant(0.f); d[Variant("clips")]=Variant(Array());
    return d;
}
Array add_point(Array points,float time,float value) {
    Array result; bool added=false;
    for (const Variant &v:points.vec()) {
        Vector2 p=v.as_vector2();
        if (!added && p.x>=time) {
            result.push_back(Variant(Vector2(time,value))); added=true;
            if (p.x==time) continue;
        }
        result.push_back(v);
    }
    if (!added) result.push_back(Variant(Vector2(time,value)));
    return result;
}
void inspect_samples(AudioStream *stream) {
    if (stream->is_streaming()) { ImGui::TextDisabled("WAV disque : analyse du master disponible pendant la lecture."); return; }
    static Ref<AudioStream> cached;
    static std::array<float,256> waveform{};
    static std::array<float,64> spectrum{};
    if (cached.ptr()!=stream) {
    cached=Ref<AudioStream>(stream);
    auto data=stream->get_samples();
    if (!data || data->size()<2) return;
    size_t frames=data->size()/2;
    for (size_t i=0;i<waveform.size();++i) {
        size_t a=i*frames/waveform.size(), b=(i+1)*frames/waveform.size();
        float peak=0;
        for (size_t j=a;j<std::max(a+1,b) && j<frames;++j) {
            float s=((*data)[j*2]+(*data)[j*2+1])*.5f;
            if (std::abs(s)>std::abs(peak)) peak=s;
        }
        waveform[i]=peak;
    }
    // Analyse du premier bloc de la ressource, calculee hors du callback audio.
    constexpr int n=128;
    for (int k=0;k<64;++k) {
        double re=0,im=0;
        for (int j=0;j<n && (size_t)j<frames;++j) {
            double x=((*data)[j*2]+(*data)[j*2+1])*.5*(.5-.5*std::cos(6.283185307*j/(n-1)));
            double a=6.283185307*k*j/n; re+=x*std::cos(a); im-=x*std::sin(a);
        }
        spectrum[k]=(float)std::sqrt(re*re+im*im)/n;
    }
    }
    ImGui::PlotLines("Forme d'onde",waveform.data(),(int)waveform.size(),0,nullptr,-1,1,ImVec2(-1,90));
    ImGui::PlotHistogram("Spectre du debut",spectrum.data(),64,0,nullptr,0,.5f,ImVec2(-1,70));
}
void draw_master_monitor(AudioServer &server) {
    std::array<float,AudioServer::MONITOR_FRAMES*2> data{};
    size_t n=server.copy_monitor_samples(data.data(),AudioServer::MONITOR_FRAMES);
    if (!n) { ImGui::TextDisabled("Aucun bloc audio disponible."); return; }
    float peak[2]={}, rms[2]={}; int clips=0;
    std::array<float,256> wave{};
    for (size_t i=0;i<n;++i) {
        for (int c=0;c<2;++c) {
            float x=data[2*i+c]; peak[c]=std::max(peak[c],std::abs(x)); rms[c]+=x*x;
            if (std::abs(x)>=1) ++clips;
        }
        wave[i*wave.size()/n]=(data[2*i]+data[2*i+1])*.5f;
    }
    ImGui::Text("Peak L/R %.3f / %.3f | RMS %.3f / %.3f | Echantillons limites %d",
        peak[0],peak[1],std::sqrt(rms[0]/n),std::sqrt(rms[1]/n),clips);
    ImGui::PlotLines("Master stereo replie",wave.data(),(int)wave.size(),0,nullptr,-1,1,ImVec2(-1,75));
    std::array<float,64> spectrum{};
    size_t count=std::min(n,(size_t)128);
    for (size_t k=0;k<spectrum.size();++k) {
        double re=0,im=0;
        for (size_t j=0;j<count;++j) {
            double x=(data[2*(n-count+j)]+data[2*(n-count+j)+1])*.5;
            double window=.5-.5*std::cos(6.283185307*j/std::max((size_t)1,count-1));
            double angle=6.283185307*k*j/128;
            re+=x*window*std::cos(angle); im-=x*window*std::sin(angle);
        }
        spectrum[k]=(float)std::sqrt(re*re+im*im)/count;
    }
    ImGui::PlotHistogram("Spectre master",spectrum.data(),64,0,nullptr,0,.5f,ImVec2(-1,75));
}
}
void EditorNode::_draw_audio_studio() {
    AudioServer *server=AudioServer::get_singleton();
    if (!show_audio_studio) {
        if (server && audio_studio_transport.is_playing()) audio_studio_transport.stop(*server);
        return;
    }
    if (!audio_studio_project.is_valid()) audio_studio_project.instantiate();
    if (server) {
        audio_studio_transport.update(**audio_studio_project,*server,frame_delta);
        audio_snapshot_transition.update(*server,frame_delta);
    }
    if (!ImGui::Begin("MEX Audio Studio###AudioStudio",&show_audio_studio)) { ImGui::End(); return; }
    if (!server) { ImGui::TextDisabled("Serveur audio indisponible."); ImGui::End(); return; }
    if (ImGui::Button("Nouveau")) {
        audio_studio_transport.stop(*server); audio_studio_project.instantiate();
        audio_studio_path.clear(); audio_studio_inspect.unref(); audio_studio_track=0;
    }
    ImGui::SameLine();
    if (ImGui::Button("Ouvrir")) _open_file_dialog("Ouvrir un projet audio",{"res"},false,[this](const String &path) {
        Ref<Resource> res=ResourceLoader::load(path);
        Ref<AudioStudioProject> p=Object::cast_to<AudioStudioProject>(res.ptr());
        if (!p.is_valid()) { audio_studio_status="Ressource audio studio invalide."; return; }
        if (auto *s=AudioServer::get_singleton()) audio_studio_transport.stop(*s);
        audio_studio_project=p; audio_studio_path=path; audio_studio_track=0; audio_studio_inspect.unref();
    });
    ImGui::SameLine();
    if (ImGui::Button("Enregistrer sous")) _open_file_dialog("Enregistrer le projet audio",{"res"},true,[this](const String &path) {
        Error e=ResourceSaver::save(path,audio_studio_project);
        if (e==OK) { audio_studio_path=path; audio_studio_status="Projet enregistre."; }
        else audio_studio_status="Echec de l'enregistrement.";
    });
    ImGui::SameLine();
    if (ImGui::Button("Mixeur et effets")) { show_audio_mixer=true; ImGui::SetWindowFocus("###AudioMixer"); }
    if (!audio_studio_path.empty()) ImGui::TextUnformatted(audio_studio_path.c_str());
    if (ImGui::Button(audio_studio_transport.is_playing()?"Pause":"Lecture")) {
        if (audio_studio_transport.is_playing()) audio_studio_transport.stop(*server,false);
        else audio_studio_transport.play();
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop")) audio_studio_transport.stop(*server);
    ImGui::SameLine(); ImGui::Checkbox("Boucle",&audio_studio_loop);
    audio_studio_transport.set_loop(audio_studio_loop);
    double end=1;
    Array tracks=audio_studio_project->get_tracks();
    for (const Variant &v:tracks.vec()) {
        Array clips=v.as_dictionary().get(Variant("clips"),Variant(Array())).as_array();
        for (const Variant &c:clips.vec()) {
            Dictionary d=c.as_dictionary();
            end=std::max(end,d.get(Variant("start"),Variant(0.)).as_float()+d.get(Variant("length"),Variant(0.)).as_float());
        }
    }
    float time=(float)audio_studio_transport.get_position();
    if (ImGui::SliderFloat("Tete de lecture",&time,0,(float)end,"%.3f s")) audio_studio_transport.seek(*server,time);
    if (ImGui::BeginTabBar("##audio_studio")) {
        if (ImGui::BeginTabItem("Arrangement")) {
            ImGui::SliderFloat("Zoom timeline",&audio_studio_pixels_per_second,10,250,"%.0f px/s");
            ImGui::BeginChild("##audio_timeline",ImVec2(0,150),true,ImGuiWindowFlags_HorizontalScrollbar);
            float scale=audio_studio_pixels_per_second;
            for (int i=0;i<tracks.size();++i) {
                Dictionary track=tracks[i].as_dictionary();
                Array clips=track.get(Variant("clips"),Variant(Array())).as_array();
                ImGui::PushID(i);
                ImVec2 origin=ImGui::GetCursorScreenPos();
                float width=std::max(ImGui::GetContentRegionAvail().x,(float)end*scale+20);
                ImGui::InvisibleButton("##row",ImVec2(width,26));
                auto *draw=ImGui::GetWindowDrawList();
                draw->AddRectFilled(origin,ImVec2(origin.x+width,origin.y+25),IM_COL32(45,49,58,255));
                for (int c=0;c<clips.size();++c) {
                    Dictionary clip=clips[c].as_dictionary();
                    float start=(float)clip.get(Variant("start"),Variant(0.)).as_float();
                    float len=(float)clip.get(Variant("length"),Variant(0.)).as_float();
                    ImVec2 a(origin.x+start*scale,origin.y+2), b(a.x+len*scale,origin.y+24);
                    bool selected=i==audio_studio_track && c==audio_studio_clip;
                    draw->AddRectFilled(a,b,selected?IM_COL32(72,145,185,255):IM_COL32(54,105,139,255),3);
                    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                        ImGui::GetIO().MousePos.x>=a.x && ImGui::GetIO().MousePos.x<=b.x) {
                        audio_studio_track=i; audio_studio_clip=c;
                        String path=clip.get(Variant("path"),Variant(String())).as_string();
                        audio_studio_inspect=load_studio_stream(path,clip.get(Variant("disk"),Variant(false)).as_bool());
                    }
                }
                float cursor=origin.x+(float)audio_studio_transport.get_position()*scale;
                draw->AddLine(ImVec2(cursor,origin.y),ImVec2(cursor,origin.y+25),IM_COL32(255,205,80,255),2);
                ImGui::PopID();
            }
            ImGui::EndChild();
            if (ImGui::Button("+ Piste")) {
                tracks.push_back(Variant(new_track(tracks.size()))); audio_studio_project->set_tracks(tracks);
                audio_studio_track=tracks.size()-1;
            }
            for (int i=0;i<tracks.size();++i) {
                Dictionary t=tracks[i].as_dictionary();
                String name=t.get(Variant("name"),Variant("Piste")).as_string();
                ImGui::PushID(i);
                if (ImGui::Selectable(name.c_str(),audio_studio_track==i)) { audio_studio_track=i; audio_studio_clip=0; }
                ImGui::PopID();
            }
            if (audio_studio_track>=0 && audio_studio_track<tracks.size()) {
                int index=audio_studio_track;
                Dictionary t=tracks[index].as_dictionary().duplicate();
                String name=t.get(Variant("name"),Variant("Piste")).as_string();
                String bus=t.get(Variant("bus"),Variant("Master")).as_string();
                float db=(float)t.get(Variant("volume_db"),Variant(0.)).as_float();
                float pan=(float)t.get(Variant("pan"),Variant(0.)).as_float();
                bool mute=t.get(Variant("mute"),Variant(false)).as_bool(), solo=t.get(Variant("solo"),Variant(false)).as_bool();
                bool changed=ImGui::InputText("Nom piste",&name);
                changed|=ImGui::SliderFloat("Volume piste",&db,-80,24,"%.1f dB");
                changed|=ImGui::SliderFloat("Pan",&pan,-1,1);
                changed|=ImGui::Checkbox("Muet piste",&mute); ImGui::SameLine(); changed|=ImGui::Checkbox("Solo piste",&solo);
                if (ImGui::BeginCombo("Bus",bus.c_str())) {
                    for (int b=0;b<server->get_bus_count();++b) {
                        String n=server->get_bus_name(b);
                        if (ImGui::Selectable(n.c_str(),n==bus)) { bus=n; changed=true; }
                    }
                    ImGui::EndCombo();
                }
                t[Variant("name")]=Variant(name); t[Variant("bus")]=Variant(bus);
                t[Variant("volume_db")]=Variant(db); t[Variant("pan")]=Variant(pan);
                t[Variant("mute")]=Variant(mute); t[Variant("solo")]=Variant(solo);
                Array clips=t.get(Variant("clips"),Variant(Array())).as_array().duplicate();
                bool add_audio=ImGui::Button("+ Clip audio");
                ImGui::SameLine();
                bool disk_audio=ImGui::Button("+ WAV disque");
                if (add_audio || disk_audio) {
                    _open_file_dialog("Ajouter un clip audio",disk_audio?std::vector<String>{"wav"}:std::vector<String>{"wav","ogg","mp3"},false,[this,index,disk_audio](const String &path) {
                        if (!audio_studio_project.is_valid()) return;
                        Ref<AudioStream> s=load_studio_stream(path,disk_audio);
                        Array ts=audio_studio_project->get_tracks();
                        if (!s.is_valid() || index>=ts.size() || s->get_length()<=0) { audio_studio_status="Audio illisible."; return; }
                        Dictionary track=ts[index].as_dictionary().duplicate();
                        Array cs=track.get(Variant("clips"),Variant(Array())).as_array().duplicate();
                        Dictionary c; c[Variant("path")]=Variant(path); c[Variant("start")]=Variant(0.);
                        c[Variant("offset")]=Variant(0.); c[Variant("length")]=Variant(s->get_length());
                        c[Variant("disk")]=Variant(disk_audio);
                        cs.push_back(Variant(c)); track[Variant("clips")]=Variant(cs); ts[index]=Variant(track);
                        audio_studio_project->set_tracks(ts);
                    });
                }
                for (int c=0;c<clips.size();++c) {
                    ImGui::PushID(c);
                    Dictionary clip=clips[c].as_dictionary().duplicate();
                    String path=clip.get(Variant("path"),Variant(String())).as_string();
                    if (ImGui::Selectable(path.c_str(),audio_studio_clip==c)) {
                        audio_studio_clip=c;
                        audio_studio_inspect=load_studio_stream(path,clip.get(Variant("disk"),Variant(false)).as_bool());
                    }
                    float start=(float)clip.get(Variant("start"),Variant(0.)).as_float();
                    float offset=(float)clip.get(Variant("offset"),Variant(0.)).as_float();
                    float length=(float)clip.get(Variant("length"),Variant(1.)).as_float();
                    bool edit=ImGui::DragFloat("Debut",&start,.01f,0,36000);
                    edit|=ImGui::DragFloat("Entree source",&offset,.01f,0,36000);
                    edit|=ImGui::DragFloat("Duree",&length,.01f,.001f,36000);
                    if (edit) {
                        clip[Variant("start")]=Variant(start); clip[Variant("offset")]=Variant(offset);
                        clip[Variant("length")]=Variant(length); clips[c]=Variant(clip); changed=true;
                    }
                    if (ImGui::SmallButton("Dupliquer clip")) {
                        clip[Variant("start")]=Variant(start+length);
                        clips.push_back(Variant(clip)); changed=true; ImGui::PopID(); break;
                    }
                    ImGui::SameLine();
                    double cut=audio_studio_transport.get_position()-start;
                    ImGui::BeginDisabled(cut<=0 || cut>=length);
                    bool split=ImGui::SmallButton("Couper a la tete");
                    ImGui::EndDisabled();
                    if (split && cut>0 && cut<length) {
                        Dictionary right=clip.duplicate();
                        right[Variant("start")]=Variant(start+cut); right[Variant("offset")]=Variant(offset+cut);
                        right[Variant("length")]=Variant(length-cut);
                        clip[Variant("length")]=Variant(cut); clips[c]=Variant(clip);
                        clips.insert(c+1,Variant(right)); changed=true; ImGui::PopID(); break;
                    }
                    if (ImGui::SmallButton("Supprimer clip")) { clips.remove_at(c); changed=true; ImGui::PopID(); break; }
                    ImGui::PopID();
                }
                if (changed) {
                    audio_studio_transport.stop(*server,false);
                    t[Variant("clips")]=Variant(clips); tracks[index]=Variant(t); audio_studio_project->set_tracks(tracks);
                }
                if (ImGui::CollapsingHeader("Automatisation de piste")) {
                    static float point_time=0, point_value=0;
                    static int parameter=0;
                    const char *params[]={"Volume dB","Pan"};
                    ImGui::Combo("Parametre",&parameter,params,2);
                    ImGui::DragFloat("Temps du point",&point_time,.01f,0,36000);
                    ImGui::DragFloat("Valeur du point",&point_value,.01f,parameter?-1.f:-80.f,parameter?1.f:24.f);
                    const char *key=parameter?"pan_curve":"volume_curve";
                    Array curve=t.get(Variant(key),Variant(Array())).as_array().duplicate();
                    if (ImGui::Button("Ajouter ou remplacer le point")) {
                        curve=add_point(curve,point_time,point_value); changed=true;
                    }
                    for (int p=0;p<curve.size();++p) {
                        Vector2 xy=curve[p].as_vector2(); ImGui::PushID(p);
                        ImGui::Text("%.3f s : %.3f",xy.x,xy.y); ImGui::SameLine();
                        if (ImGui::SmallButton("Retirer")) { curve.remove_at(p); changed=true; ImGui::PopID(); break; }
                        ImGui::PopID();
                    }
                    if (changed) {
                        t[Variant(key)]=Variant(curve); tracks[index]=Variant(t); audio_studio_project->set_tracks(tracks);
                    }
                }
                if (ImGui::Button("Supprimer piste")) {
                    audio_studio_transport.stop(*server,false); tracks.remove_at(index);
                    audio_studio_project->set_tracks(tracks); audio_studio_track=0;
                }
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Snapshots")) {
            ImGui::InputText("Nom du snapshot",&audio_snapshot_name);
            if (ImGui::Button("Capturer le mixeur")) audio_studio_project->capture_snapshot(audio_snapshot_name,*server);
            static float blend=1;
            ImGui::SliderFloat("Facteur de rappel",&blend,0,1);
            ImGui::DragFloat("Duree de transition",&audio_snapshot_seconds,.1f,0,60,"%.1f s");
            Dictionary snapshots=audio_studio_project->get_snapshots();
            for (const auto &entry:snapshots.map()) {
                String name=entry.first.as_string(); ImGui::PushID(name.c_str());
                if (ImGui::Button("Rappeler")) audio_studio_project->apply_snapshot(name,*server,blend);
                ImGui::SameLine();
                if (ImGui::Button("Transition")) audio_snapshot_transition.start(**audio_studio_project,name,*server,audio_snapshot_seconds);
                ImGui::SameLine(); ImGui::TextUnformatted(name.c_str()); ImGui::PopID();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Spatial 3D")) {
            ImGui::BeginDisabled(!scene_root);
            if (ImGui::Button("Ajouter une zone acoustique")) _create_node("AudioZone3D",scene_root);
            ImGui::EndDisabled();
            std::vector<Node *> nodes; collect_audio_nodes(scene_root,nodes);
            for (Node *node:nodes) {
                String path=scene_root->get_path_to(node);
                if (ImGui::Selectable(path.c_str(),_get_selected()==node)) _select(node);
            }
            if (auto *source=Object::cast_to<AudioStreamPlayer3D>(_get_selected())) {
                float unit=source->get_unit_size(), radius=source->get_max_distance();
                float db=source->get_volume_db(), angle=source->get_emission_angle();
                bool cone=source->is_emission_angle_enabled();
                bool changed=ImGui::DragFloat("Distance unite",&unit,.1f,.1f,10000);
                changed|=ImGui::DragFloat("Distance maximale (0 illimitee)",&radius,.1f,0,10000);
                changed|=ImGui::SliderFloat("Volume source",&db,-80,24,"%.1f dB");
                changed|=ImGui::Checkbox("Cone d'emission",&cone);
                bool occlusion=source->is_occlusion_enabled();
                changed|=ImGui::Checkbox("Occlusion physique",&occlusion);
                changed|=ImGui::SliderFloat("Angle",&angle,.1f,90,"%.1f deg");
                if (changed && _is_editable(source)) {
                    source->set_unit_size(unit); source->set_max_distance(radius); source->set_volume_db(db);
                    source->set_emission_angle_enabled(cone); source->set_emission_angle(angle); _mark_modified();
                    source->set_occlusion_enabled(occlusion);
                }
                if (ImGui::Button(source->is_playing()?"Arreter source":"Lire source")) {
                    if (source->is_playing()) source->stop(); else source->play();
                }
                ImGui::TextDisabled("Les rayons et le cone sont visibles dans la vue 3D principale.");
            }
            if (auto *zone=Object::cast_to<AudioZone3D>(_get_selected())) {
                Vector3 ext=zone->get_half_extents();
                float radius=zone->get_radius(),fade=zone->get_fade(),wet=zone->get_wet();
                float room=zone->get_room(),damping=zone->get_damping();
                bool sphere=zone->is_sphere(),enabled=zone->is_enabled();
                bool changed=ImGui::Checkbox("Zone active",&enabled);
                changed|=ImGui::Checkbox("Zone spherique",&sphere);
                if (sphere) changed|=ImGui::DragFloat("Rayon",&radius,.1f,.01f,10000);
                else changed|=ImGui::DragFloat3("Demi dimensions",&ext.x,.1f,.01f,10000);
                changed|=ImGui::DragFloat("Fondu de bord",&fade,.1f,0,10000);
                changed|=ImGui::SliderFloat("Envoi reverberation",&wet,0,1);
                changed|=ImGui::SliderFloat("Salle",&room,0,1);
                changed|=ImGui::SliderFloat("Amortissement",&damping,0,1);
                if (changed && _is_editable(zone)) {
                    zone->set_enabled(enabled); zone->set_sphere(sphere); zone->set_half_extents(ext);
                    zone->set_radius(radius); zone->set_fade(fade); zone->set_wet(wet);
                    zone->set_room(room); zone->set_damping(damping); _mark_modified();
                }
            }
            if (auto *listener=Object::cast_to<AudioListener3D>(_get_selected())) {
                if (ImGui::Button("Rendre cet auditeur courant") && _is_editable(listener)) {
                    listener->make_current(); _mark_modified();
                }
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Analyse")) {
            ImGui::Text("Master : %.1f dBFS",server->get_bus_peak_volume_db(0));
            draw_master_monitor(*server);
            ImGui::Separator();
            if (audio_studio_inspect.is_valid()) inspect_samples(audio_studio_inspect.ptr());
            else ImGui::TextDisabled("Selectionner un clip dans l'arrangement pour analyser sa source.");
            ImGui::EndTabItem();
        }
    }
    if (!audio_studio_status.empty()) ImGui::TextWrapped("%s",audio_studio_status.c_str());
    ImGui::End();
}
