#include "editor/audio/editor_audio_mixer.h"

#include "servers/audio_server.h"
#include "servers/audio_effects.h"
#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace mex::editor {

namespace {

enum AudioEffectChoice {
    EFFECT_AMPLIFY,
    EFFECT_LOWPASS,
    EFFECT_HIGHPASS,
    EFFECT_DELAY,
    EFFECT_REVERB,
    EFFECT_DISTORTION,
    EFFECT_LIMITER,
    EFFECT_COMPRESSOR,
    EFFECT_GATE,
    EFFECT_EQ,
    EFFECT_CHORUS, EFFECT_FLANGER, EFFECT_PHASER, EFFECT_WIDTH, EFFECT_MULTIBAND,
    EFFECT_COUNT
};

const char *effect_names[EFFECT_COUNT] = {
    "Amplification", "Filtre passe-bas", "Filtre passe-haut",
    "Delay", "Reverb", "Distortion", "Limiter", "Compresseur", "Noise gate", "Egaliseur 3 bandes",
    "Chorus", "Flanger", "Phaser", "Largeur stereo", "Compresseur multibande"
};

void draw_effect_parameters(const Ref<AudioEffect> &effect) {
    if (AudioEffectAmplify *e = Object::cast_to<AudioEffectAmplify>(effect.ptr())) {
        float value = e->get_volume_db();
        if (ImGui::SliderFloat("Gain", &value, -24.0f, 24.0f, "%.1f dB")) e->set_volume_db(value);
    } else if (AudioEffectFilter *e = Object::cast_to<AudioEffectFilter>(effect.ptr())) {
        float cutoff = e->get_cutoff();
        if (ImGui::SliderFloat("Fréquence de coupure", &cutoff, 20.0f, 20000.0f, "%.0f Hz", ImGuiSliderFlags_Logarithmic)) e->set_cutoff(cutoff);
        float resonance = e->get_resonance();
        if (ImGui::SliderFloat("Résonance", &resonance, 0.0f, 1.0f)) e->set_resonance(resonance);
    } else if (AudioEffectDelay *e = Object::cast_to<AudioEffectDelay>(effect.ptr())) {
        float delay = e->get_delay_ms();
        if (ImGui::SliderFloat("Délai", &delay, 1.0f, 2000.0f, "%.0f ms")) e->set_delay_ms(delay);
        float feedback = e->get_feedback();
        if (ImGui::SliderFloat("Feedback", &feedback, 0.0f, 0.95f)) e->set_feedback(feedback);
        float wet = e->get_wet();
        if (ImGui::SliderFloat("Wet", &wet, 0.0f, 1.0f)) e->set_wet(wet);
    } else if (AudioEffectReverb *e = Object::cast_to<AudioEffectReverb>(effect.ptr())) {
        float room = e->get_room_size();
        if (ImGui::SliderFloat("Taille de la salle", &room, 0.0f, 1.0f)) e->set_room_size(room);
        float damping = e->get_damping();
        if (ImGui::SliderFloat("Amortissement", &damping, 0.0f, 1.0f)) e->set_damping(damping);
        float wet = e->get_wet();
        if (ImGui::SliderFloat("Wet", &wet, 0.0f, 1.0f)) e->set_wet(wet);
    } else if (AudioEffectDistortion *e = Object::cast_to<AudioEffectDistortion>(effect.ptr())) {
        float drive = e->get_drive();
        if (ImGui::SliderFloat("Drive", &drive, 0.0f, 1.0f)) e->set_drive(drive);
        float gain = e->get_post_gain();
        if (ImGui::SliderFloat("Gain de sortie", &gain, -24.0f, 12.0f, "%.1f dB")) e->set_post_gain(gain);
    } else if (AudioEffectCompressor *e = Object::cast_to<AudioEffectCompressor>(effect.ptr())) {
        float t=e->get_threshold(), r=e->get_ratio(), a=e->get_attack(), rel=e->get_release(), m=e->get_makeup();
        if (ImGui::SliderFloat("Seuil",&t,-60,0,"%.1f dB")) e->set_threshold(t);
        if (ImGui::SliderFloat("Ratio",&r,1,20)) e->set_ratio(r);
        if (ImGui::SliderFloat("Attaque",&a,.1f,200,"%.1f ms")) e->set_attack(a);
        if (ImGui::SliderFloat("Relachement",&rel,1,2000,"%.0f ms")) e->set_release(rel);
        if (ImGui::SliderFloat("Compensation",&m,-24,24,"%.1f dB")) e->set_makeup(m);
    } else if (AudioEffectNoiseGate *e = Object::cast_to<AudioEffectNoiseGate>(effect.ptr())) {
        float t=e->get_threshold(), a=e->get_attack(), r=e->get_release();
        if (ImGui::SliderFloat("Seuil",&t,-80,0,"%.1f dB")) e->set_threshold(t);
        if (ImGui::SliderFloat("Attaque",&a,.1f,200,"%.1f ms")) e->set_attack(a);
        if (ImGui::SliderFloat("Relachement",&r,1,2000,"%.0f ms")) e->set_release(r);
    } else if (AudioEffectModulation *e=Object::cast_to<AudioEffectModulation>(effect.ptr())) {
        float r=e->get_rate(), d=e->get_depth(), w=e->get_wet();
        if (ImGui::SliderFloat("Frequence LFO",&r,.01f,20,"%.2f Hz")) e->set_rate(r);
        if (ImGui::SliderFloat("Profondeur",&d,0,1)) e->set_depth(d);
        if (ImGui::SliderFloat("Wet",&w,0,1)) e->set_wet(w);
    } else if (AudioEffectStereoWidth *e=Object::cast_to<AudioEffectStereoWidth>(effect.ptr())) {
        float w=e->get_width(); if (ImGui::SliderFloat("Largeur",&w,0,2)) e->set_width(w);
    } else if (AudioEffectMultiband *e=Object::cast_to<AudioEffectMultiband>(effect.ptr())) {
        float t=e->get_threshold(),r=e->get_ratio();
        if (ImGui::SliderFloat("Seuil",&t,-60,0,"%.1f dB")) e->set_threshold(t);
        if (ImGui::SliderFloat("Ratio",&r,1,20)) e->set_ratio(r);
    } else if (AudioEffectEQ3 *e = Object::cast_to<AudioEffectEQ3>(effect.ptr())) {
        float l=e->get_low(), m=e->get_mid(), h=e->get_high();
        if (ImGui::SliderFloat("Graves",&l,-24,24,"%.1f dB")) e->set_low(l);
        if (ImGui::SliderFloat("Mediums",&m,-24,24,"%.1f dB")) e->set_mid(m);
        if (ImGui::SliderFloat("Aigus",&h,-24,24,"%.1f dB")) e->set_high(h);
    } else if (AudioEffectLimiter *e = Object::cast_to<AudioEffectLimiter>(effect.ptr())) {
        float ceiling = e->get_ceiling_db();
        if (ImGui::SliderFloat("Plafond", &ceiling, -24.0f, 0.0f, "%.1f dB")) e->set_ceiling_db(ceiling);
        float release = e->get_release_ms();
        if (ImGui::SliderFloat("Release", &release, 1.0f, 1000.0f, "%.0f ms")) e->set_release_ms(release);
    }
}

Ref<AudioEffect> create_effect(int choice) {
    Ref<AudioEffect> result;
    switch (choice) {
        case EFFECT_AMPLIFY: { Ref<AudioEffectAmplify> e; e.instantiate(); result = e; } break;
        case EFFECT_LOWPASS: { Ref<AudioEffectLowPassFilter> e; e.instantiate(); result = e; } break;
        case EFFECT_HIGHPASS: { Ref<AudioEffectHighPassFilter> e; e.instantiate(); result = e; } break;
        case EFFECT_DELAY: { Ref<AudioEffectDelay> e; e.instantiate(); result = e; } break;
        case EFFECT_REVERB: { Ref<AudioEffectReverb> e; e.instantiate(); result = e; } break;
        case EFFECT_DISTORTION: { Ref<AudioEffectDistortion> e; e.instantiate(); result = e; } break;
        case EFFECT_LIMITER: { Ref<AudioEffectLimiter> e; e.instantiate(); result = e; } break;
        case EFFECT_COMPRESSOR: { Ref<AudioEffectCompressor> e; e.instantiate(); result = e; } break;
        case EFFECT_GATE: { Ref<AudioEffectNoiseGate> e; e.instantiate(); result = e; } break;
        case EFFECT_EQ: { Ref<AudioEffectEQ3> e; e.instantiate(); result = e; } break;
        case EFFECT_CHORUS: case EFFECT_FLANGER: case EFFECT_PHASER: {
            Ref<AudioEffectModulation> e; e.instantiate(); e->set_mode(choice-EFFECT_CHORUS); result=e;
        } break;
        case EFFECT_WIDTH: { Ref<AudioEffectStereoWidth> e; e.instantiate(); result=e; } break;
        case EFFECT_MULTIBAND: { Ref<AudioEffectMultiband> e; e.instantiate(); result=e; } break;
        default: break;
    }
    return result;
}

} // namespace

void draw_audio_mixer(AudioMixerState &state) {
    if (!ImGui::Begin("Mixeur audio###AudioMixer")) {
        ImGui::End();
        return;
    }

    AudioServer *audio = AudioServer::get_singleton();
    ImGui::TextDisabled("STUDIO AUDIO");
    ImGui::SameLine();
    ImGui::Text("%d voix actives", audio ? audio->get_active_voice_count() : 0);
    ImGui::Separator();

    if (!audio) {
        ImGui::TextDisabled("Le serveur audio n'est pas initialisé.");
        ImGui::End();
        return;
    }

    if (ImGui::Button("+ Ajouter un bus")) {
        audio->add_bus("Bus");
        state.selected_bus = audio->get_bus_count() - 1;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%d bus  |  %d Hz", audio->get_bus_count(), audio->get_mix_rate());
    ImGui::Separator();

    const float list_width = std::max(120.0f, ImGui::GetContentRegionAvail().x * 0.28f);
    ImGui::BeginChild("##buslist", ImVec2(list_width, 0), true);
    for (int i = 0; i < audio->get_bus_count(); ++i) {
        ImGui::PushID(i);
        const std::string name = audio->get_bus_name(i).c_str();
        const bool selected = state.selected_bus == i;
        if (ImGui::Selectable(name.c_str(), selected)) state.selected_bus = i;
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("##busdetails", ImVec2(0, 0), false);
    const int bus = std::clamp(state.selected_bus, 0, audio->get_bus_count() - 1);
    if (bus >= 0) {
        ImGui::Text("%s", audio->get_bus_name(bus).c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Renommer")) {
            std::snprintf(state.rename_buffer, sizeof(state.rename_buffer), "%s", audio->get_bus_name(bus).c_str());
            ImGui::OpenPopup("Renommer le bus");
        }
        if (ImGui::BeginPopup("Renommer le bus")) {
            ImGui::InputText("Nom", state.rename_buffer, sizeof(state.rename_buffer));
            if (ImGui::Button("Valider")) {
                audio->set_bus_name(bus, state.rename_buffer);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Annuler")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        float volume = audio->get_bus_volume_db(bus);
        if (ImGui::SliderFloat("Volume", &volume, -60.0f, 6.0f, "%.1f dB")) audio->set_bus_volume_db(bus, volume);
        bool mute = audio->is_bus_mute(bus);
        if (ImGui::Checkbox("Muet", &mute)) audio->set_bus_mute(bus, mute);
        ImGui::SameLine();
        bool solo = audio->is_bus_solo(bus);
        if (ImGui::Checkbox("Solo", &solo)) audio->set_bus_solo(bus, solo);
        bool bypass = audio->is_bus_bypassing_effects(bus);
        if (ImGui::Checkbox("Contourner les effets", &bypass)) audio->set_bus_bypass_effects(bus, bypass);

        ImGui::Separator();
        ImGui::Text("Routage");
        if (bus > 0) {
            const int current_send = audio->get_bus_index(audio->get_bus_send(bus));
            const String preview = current_send >= 0 ? audio->get_bus_name(current_send) : "Master";
            if (ImGui::BeginCombo("Envoyer vers", preview.c_str())) {
                for (int target = 0; target < bus; ++target) {
                    const std::string target_name = audio->get_bus_name(target).c_str();
                    if (ImGui::Selectable(target_name.c_str(), target == current_send)) audio->set_bus_send(bus, audio->get_bus_name(target));
                }
                ImGui::EndCombo();
            }
        }

        ImGui::Separator();
        ImGui::Text("Niveau de sortie");
        const float peak_db = audio->get_bus_peak_volume_db(bus);
        ImGui::Text("%.1f dBFS", peak_db);
        ImGui::ProgressBar(std::clamp((peak_db + 60.0f) / 60.0f, 0.0f, 1.0f), ImVec2(-1, 10));

        ImGui::Separator();
        ImGui::Text("Chaîne d'effets");
        // L'ajout est déclenché explicitement : ouvrir le panneau ne modifie jamais
        // la chaîne d'effets du bus.
        static int pending_effect = EFFECT_AMPLIFY;
        if (ImGui::BeginCombo("Type d'effet", effect_names[pending_effect])) {
            for (int i = 0; i < EFFECT_COUNT; ++i) {
                if (ImGui::Selectable(effect_names[i], pending_effect == i)) pending_effect = i;
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Insérer")) {
            Ref<AudioEffect> effect = create_effect(pending_effect);
            if (effect.is_valid()) audio->add_bus_effect(bus, effect);
        }

        const int effect_count = audio->get_bus_effect_count(bus);
        if (effect_count == 0) ImGui::TextDisabled("Aucun effet dans cette chaîne.");
        for (int i = 0; i < effect_count; ++i) {
            ImGui::PushID(i);
            Ref<AudioEffect> effect = audio->get_bus_effect(bus, i);
            bool enabled = audio->is_bus_effect_enabled(bus, i);
            ImGui::Separator();
            ImGui::Text("Effet %d", i + 1);
            ImGui::SameLine();
            if (ImGui::Checkbox("Actif", &enabled)) audio->set_bus_effect_enabled(bus, i, enabled);
            ImGui::SameLine();
            if (ImGui::SmallButton("Supprimer")) {
                audio->remove_bus_effect(bus, i);
                ImGui::PopID();
                break;
            }
            if (effect.is_valid()) draw_effect_parameters(effect);
            ImGui::PopID();
        }

        if (bus > 0) {
            ImGui::Separator();
            if (ImGui::Button("Supprimer ce bus")) {
                audio->remove_bus(bus);
                state.selected_bus = 0;
            }
        }
    }
    ImGui::EndChild();
    ImGui::End();
}

} // namespace mex::editor
