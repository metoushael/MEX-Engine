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

void EditorNode::_anim_preview_apply(AnimationPlayer *p_player) {
	Node *base = p_player->get_parent();
	if (!base || !p_player->has_animation(anim_current)) {
		return;
	}
	const Array track_list = p_player->get_track_list(anim_current);
	for (const Variant &track_name : track_list.vec()) {
		const String track = track_name.as_string();
		const size_t colon = track.rfind(':');
		if (colon == String::npos) {
			continue;
		}
		const String path = track.substr(0, colon);
		Node *node = (path.empty() || path == ".") ? base : base->get_node_or_null(path);
		if (node) {
			_anim_backup_property(node, track.substr(colon + 1));
		}
	}
	p_player->apply(anim_current, anim_time);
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

	if (focus_animation) {
		ImGui::SetNextWindowFocus();
		focus_animation = false;
	}
	if (!ImGui::Begin(ICON_DOCK_ANIMATION "  Animation###Animation")) {
		ImGui::End();
		return;
	}
	if (!target) {
		EditorUI::hint("Sélectionnez un AnimatedSprite2D, un AnimationPlayer, un AnimationTree ou un Skeleton3D.");
		ImGui::End();
		return;
	}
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
void EditorNode::_draw_skeleton_animation_editor(Skeleton3D *p_skeleton) {
	const Array clips = p_skeleton->get_animation_list();
	ImGui::Text("APERÇU 3D  ·  %s", p_skeleton->get_name().c_str());
	ImGui::TextDisabled("Source : %s  ·  %d os  ·  %d clip(s)", p_skeleton->get_source().c_str(), p_skeleton->get_bone_count(), (int)clips.size());
	ImGui::Separator();
	if (clips.is_empty()) {
		EditorUI::hint("Aucun clip trouvé. Importez un modèle .glb/.gltf contenant un squelette et des animations, puis sélectionnez son Skeleton3D.");
	} else {
		if (!p_skeleton->has_animation(anim_current)) {
			anim_current = clips[0].as_string();
			anim_time = 0.0;
		}
		ImGui::SetNextItemWidth(ES(230));
		if (ImGui::BeginCombo("Clip", anim_current.c_str())) {
			for (const Variant &clip_value : clips.vec()) {
				const String clip = clip_value.as_string();
				if (ImGui::Selectable(clip.c_str(), clip == anim_current)) {
					_anim_end_preview();
					anim_current = clip;
					anim_time = 0.0;
				}
			}
			ImGui::EndCombo();
		}
		const double length = p_skeleton->get_animation_length(anim_current);
		auto capture_pose = [&]() {
			if (anim_skeleton_backup_valid) return;
			anim_skeleton_pose_backup.clear();
			anim_skeleton_pose_backup.reserve((size_t)p_skeleton->get_bone_count());
			for (int bone = 0; bone < p_skeleton->get_bone_count(); ++bone) {
				anim_skeleton_pose_backup.push_back({p_skeleton->get_bone_pose_position(bone), p_skeleton->get_bone_pose_quaternion(bone), p_skeleton->get_bone_pose_scale(bone)});
			}
			anim_skeleton_previous_clip = p_skeleton->get_current_animation();
			anim_skeleton_previous_time = p_skeleton->get_current_animation_position();
			anim_skeleton_previous_playing = p_skeleton->is_playing();
			anim_skeleton_backup_valid = true;
		};
		if (ImGui::Button(p_skeleton->is_playing() ? "Pause" : "Play", ImVec2(ES(76), 0))) {
			if (p_skeleton->is_playing()) {
				p_skeleton->stop();
			} else if (!anim_current.empty()) {
				capture_pose();
				p_skeleton->set_blend_time(0.0f);
				p_skeleton->play(anim_current);
			}
		}
		ImGui::SameLine();
		if (ImGui::Button("Replay", ImVec2(76, 0)) && !anim_current.empty()) {
			capture_pose();
			p_skeleton->set_blend_time(0.0f);
			p_skeleton->play(anim_current);
		}
		ImGui::SameLine();
		if (ImGui::Button("Restaurer")) _anim_end_preview();
		float speed = (float)p_skeleton->get_speed_scale();
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ES(130));
		if (ImGui::DragFloat("Vitesse", &speed, 0.01f, 0.05f, 3.0f, "%.2fx")) p_skeleton->set_speed_scale(Math::clamp(speed, 0.05f, 3.0f));
		float position = (float)p_skeleton->get_current_animation_position();
		if (p_skeleton->get_current_animation() == anim_current) position = (float)p_skeleton->get_current_animation_position();
		else position = (float)anim_time;
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::SliderFloat("Temps", &position, 0.0f, (float)std::max(0.01, length), "%.2f s")) {
			capture_pose();
			p_skeleton->stop();
			p_skeleton->play(anim_current);
			p_skeleton->seek(position);
			anim_time = position;
		}
		if (p_skeleton->is_playing()) anim_time = p_skeleton->get_current_animation_position();
		ImGui::TextDisabled("Le modèle et son squelette sont affichés dans le viewport 3D. Les modifications de pose de l'aperçu sont restaurées avec Restaurer.");
	}
	if (ImGui::CollapsingHeader("Hiérarchie du squelette", ImGuiTreeNodeFlags_DefaultOpen)) {
		if (ImGui::BeginTable("##skeleton_bones", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY, ImVec2(0, ES(190)))) {
			ImGui::TableSetupColumn("Index", ImGuiTableColumnFlags_WidthFixed, ES(55));
			ImGui::TableSetupColumn("Os", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("Parent", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();
			for (int bone = 0; bone < p_skeleton->get_bone_count(); ++bone) {
				ImGui::TableNextRow();
				ImGui::TableNextColumn(); ImGui::Text("%d", bone);
				ImGui::TableNextColumn(); ImGui::TextUnformatted(p_skeleton->get_bone_name(bone).c_str());
				ImGui::TableNextColumn(); const int parent = p_skeleton->get_bone_parent(bone);
					ImGui::TextUnformatted(parent >= 0 ? p_skeleton->get_bone_name(parent).c_str() : "—");
			}
			ImGui::EndTable();
		}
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

	// Aperçu : avance l'animation comme en jeu.
	if (p_sprite->is_playing()) {
		p_sprite->advance(frame_delta);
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
			const bool previewing = p_sprite->is_playing() && p_sprite->get_animation() == name;
			if (ImGui::Button(previewing ? "Arrêter" : "Lire", ImVec2(-FLT_MIN, 0))) {
				if (previewing) {
					_anim_end_preview();
				} else {
					_anim_backup_property(p_sprite, "frame");
					_anim_backup_property(p_sprite, "animation");
					p_sprite->stop();
					p_sprite->set_animation(String());
					p_sprite->play(name);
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
void EditorNode::_draw_animation_tree_editor(AnimationTree *p_tree) {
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

	ImGui::SeparatorText("Graphe des états");
	if (ImGui::BeginChild("##animation_tree_graph", ImVec2(0, ES(250)), true)) {
		ImDrawList *draw = ImGui::GetWindowDrawList();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const float available_width = std::max(ES(170), ImGui::GetContentRegionAvail().x);
		const float node_height = ES(54), gap_x = ES(18), gap_y = ES(28), outer = ES(12);
		const int columns = std::max(1, (int)((available_width - outer * 2 + gap_x) / (ES(190) + gap_x)));
		const float node_width = std::max(ES(120), (available_width - outer * 2 - gap_x * (columns - 1)) / columns);
		const int rows = (int)((states.size() + (size_t)columns - 1) / (size_t)columns);
		const float content_height = std::max(ES(90), outer * 2 + rows * (node_height + gap_y));
		std::vector<ImVec2> centers(states.size());
		for (size_t i = 0; i < states.size(); ++i) {
			const float x = origin.x + outer + (float)(i % (size_t)columns) * (node_width + gap_x);
			const float y = origin.y + outer + (float)(i / (size_t)columns) * (node_height + gap_y);
			centers[i] = ImVec2(x + node_width * 0.5f, y + node_height * 0.5f);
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
				anim_tree_link_from = state;
			}
			if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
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
		ImGui::Dummy(ImVec2(available_width, content_height));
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
	ImGui::TextDisabled("Astuce : faites glisser un état vers un autre pour préparer une liaison, puis configurez son paramètre et son fondu ci-dessous.");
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
		anim_time += frame_delta * p_player->get_speed_scale();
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
