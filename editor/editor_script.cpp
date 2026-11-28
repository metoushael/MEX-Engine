// Fenêtre « Paramètres du projet ». L'éditeur de code est dans editor_code.cpp.
#include "editor_node.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/input/keyboard.h"
#include "core/io/file_access.h"
#include "core/io/resource.h"
#include "core/object/script_language.h"
#include "core/string/ustring.h"
#include "modules/mexscript/mexscript.h"
#include "modules/mexscript/mexscript_parser.h"
#include "scene/main/scene_tree.h"

#include "editor_ui.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <cstring>
#include <map>

// ---------------------------------------------------------------------------
// Paramètres du projet
// ---------------------------------------------------------------------------
void EditorNode::_save_input_map() {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	// Retire les actions supprimées.
	std::vector<String> stale;
	for (const auto &entry : ps->get_all_settings()) {
		if (str_begins_with(entry.first, "input/") && !InputMap::get_singleton()->has_action(entry.first.substr(6))) {
			stale.push_back(entry.first);
		}
		if (str_begins_with(entry.first, "input_deadzones/")) {
			stale.push_back(entry.first); // réécrites plus bas pour les actions qui en ont une
		}
	}
	for (const String &key : stale) {
		ps->erase_setting(key);
	}
	for (const auto &entry : InputMap::get_singleton()->get_action_map()) {
		Array codes;
		for (int code : entry.second) {
			codes.push_back(Variant(input_code_get_name(code)));
		}
		ps->set_setting("input/" + entry.first, Variant(codes));
		if (InputMap::get_singleton()->action_has_deadzone(entry.first)) {
			ps->set_setting("input_deadzones/" + entry.first, Variant((double)InputMap::get_singleton()->action_get_deadzone(entry.first)));
		}
	}
	if (ps->save() != OK) {
		print_error("Impossible d'enregistrer les paramètres du projet.");
	}
}

// Nom affiché d'une entrée de manette ("JoyLeftX+" reste le nom écrit dans project.mex).
static String _joy_code_label(int p_code) {
	static const std::map<String, const char *> labels = {
		{ "JoyA", "Manette : A (croix sur PlayStation)" },
		{ "JoyB", "Manette : B (rond)" },
		{ "JoyX", "Manette : X (carré)" },
		{ "JoyY", "Manette : Y (triangle)" },
		{ "JoyBack", "Manette : Back / Select" },
		{ "JoyGuide", "Manette : bouton central" },
		{ "JoyStart", "Manette : Start" },
		{ "JoyLeftStick", "Manette : clic du stick gauche" },
		{ "JoyRightStick", "Manette : clic du stick droit" },
		{ "JoyLeftShoulder", "Manette : gâchette haute gauche (LB)" },
		{ "JoyRightShoulder", "Manette : gâchette haute droite (RB)" },
		{ "JoyDpadUp", "Manette : croix haut" },
		{ "JoyDpadDown", "Manette : croix bas" },
		{ "JoyDpadLeft", "Manette : croix gauche" },
		{ "JoyDpadRight", "Manette : croix droite" },
		{ "JoyLeftX-", "Manette : stick gauche vers la gauche" },
		{ "JoyLeftX+", "Manette : stick gauche vers la droite" },
		{ "JoyLeftY-", "Manette : stick gauche vers le haut" },
		{ "JoyLeftY+", "Manette : stick gauche vers le bas" },
		{ "JoyRightX-", "Manette : stick droit vers la gauche" },
		{ "JoyRightX+", "Manette : stick droit vers la droite" },
		{ "JoyRightY-", "Manette : stick droit vers le haut" },
		{ "JoyRightY+", "Manette : stick droit vers le bas" },
		{ "JoyTriggerLeft", "Manette : gâchette gauche (LT)" },
		{ "JoyTriggerRight", "Manette : gâchette droite (RT)" },
	};
	const String name = input_code_get_name(p_code);
	const auto it = labels.find(name);
	return it == labels.end() ? name : String(it->second);
}

void EditorNode::_draw_project_settings() {
	if (!settings_open) {
		if (!capture_action.empty()) {
			capture_action.clear();
		}
		return;
	}
	ProjectSettings *ps = ProjectSettings::get_singleton();
	bool changed = false;

	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(EditorUI::dialog_size(640, 560), ImGuiCond_Appearing);
	if (!ImGui::Begin("Paramètres du projet###ProjectSettings", &settings_open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
		ImGui::End();
		return;
	}

	auto edit_string = [&](const char *p_label, const char *p_key) {
		std::string value = ps->get_setting(p_key).as_string();
		ImGui::SetNextItemWidth(ES(340));
		if (ImGui::InputText(p_label, &value)) {
			ps->set_setting(p_key, Variant(String(value)));
			changed = true;
		}
	};
	auto edit_int = [&](const char *p_label, const char *p_key, int p_min, int p_max) {
		int value = (int)ps->get_setting(p_key).as_int();
		ImGui::SetNextItemWidth(ES(160));
		if (ImGui::InputInt(p_label, &value, 0, 0)) {
			ps->set_setting(p_key, Variant((int64_t)std::clamp(value, p_min, p_max)));
			changed = true;
		}
	};
	auto edit_bool = [&](const char *p_label, const char *p_key) {
		bool value = ps->get_setting(p_key).as_bool();
		if (ImGui::Checkbox(p_label, &value)) {
			ps->set_setting(p_key, Variant(value));
			changed = true;
		}
	};

	if (ImGui::BeginTabBar("##settings_tabs")) {
		if (ImGui::BeginTabItem("Général")) {
			ImGui::SeparatorText("Application");
			edit_string("Nom du jeu", "application/name");
			edit_string("Icône du jeu", "application/icon");
			ImGui::SetItemTooltip("Image du projet, par exemple res://icon.png : logo dans le gestionnaire de projets\net icône de la fenêtre du jeu. Vide : icône de MEX.");
			if (ImGui::Button(ICON_FOLDER_OPEN "  Choisir dans le projet...##icon")) {
				_open_file_dialog("Icône du jeu", { "png", "jpg", "jpeg", "bmp" }, false, [this](const String &p_path) {
					ProjectSettings::get_singleton()->set_setting("application/icon", Variant(p_path));
					ProjectSettings::get_singleton()->save();
					_apply_project_settings();
				});
			}
			ImGui::SameLine();
			if (ImGui::Button(ICON_DOWNLOAD "  Importer de l'ordinateur...##icon")) {
				_import_image_setting("application/icon");
			}
			ImGui::SetItemTooltip("Choisit une image sur l'ordinateur (logo du jeu), la copie dans le projet\net en fait l'icône du jeu. Une image carrée de 256 pixels ou plus convient.");
			edit_string("Version", "application/version");
			ImGui::SetItemTooltip("Version du jeu, par exemple 1.0.0. Lisible en script :\nProjectSettings.get_setting(\"application/version\")");
			edit_string("Description", "application/description");
			edit_string("Studio ou auteur", "application/company");
			ImGui::SetItemTooltip("Nom affiché dans les propriétés du jeu exporté.");
			edit_string("Droits d'auteur", "application/copyright");
			ImGui::SetItemTooltip("Par exemple : © 2026 Mon Studio");
			{
				const String main_scene = ps->get_setting("application/main_scene").as_string();
				ImGui::SetNextItemWidth(ES(340));
				if (ImGui::BeginCombo("Scène principale", main_scene.empty() ? "<aucune>" : main_scene.c_str())) {
					for (const String &file : fs_files) {
						if (path_get_extension(file) != "scn") {
							continue;
						}
						if (ImGui::Selectable(file.c_str(), file == main_scene)) {
							ps->set_setting("application/main_scene", Variant(file));
							changed = true;
						}
					}
					ImGui::EndCombo();
				}
				ImGui::SetItemTooltip("Scène lancée par F5 et au démarrage du jeu");
			}

			ImGui::SeparatorText("Affichage");
			edit_int("Largeur", "display/width", 64, 7680);
			edit_int("Hauteur", "display/height", 64, 4320);
			edit_bool("Fenêtre redimensionnable", "display/resizable");
			edit_int("Largeur minimale", "display/min_width", 0, 7680);
			ImGui::SetItemTooltip("Le joueur ne peut pas réduire la fenêtre du jeu en dessous de cette largeur (0 : pas de limite)");
			edit_int("Hauteur minimale", "display/min_height", 0, 4320);
			ImGui::SetItemTooltip("Le joueur ne peut pas réduire la fenêtre du jeu en dessous de cette hauteur (0 : pas de limite)");
			edit_bool("Barre de titre sombre", "display/dark_title_bar");
			ImGui::SetItemTooltip("Barre de titre de la fenêtre du jeu en version sombre (Windows 10 et 11, GNOME et environnements proches)");
			edit_bool("Plein écran", "display/fullscreen");
			edit_bool("Agrandie au démarrage", "display/maximized");
			edit_bool("Sans bordure", "display/borderless");
			ImGui::SetItemTooltip("Fenêtre du jeu sans barre de titre ni cadre");
			edit_bool("Toujours au premier plan", "display/always_on_top");
			edit_int("Images par seconde au plus", "display/max_fps", 0, 1000);
			ImGui::SetItemTooltip("0 : pas de limite (la synchronisation verticale suffit en général)");
			edit_bool("Synchronisation verticale", "display/vsync");

			ImGui::SeparatorText("Rendu");
			{
				Color c = ps->get_setting("rendering/clear_color").as_color();
				float f[4] = { c.r, c.g, c.b, c.a };
				ImGui::SetNextItemWidth(ES(340));
				if (ImGui::ColorEdit3("Couleur de fond", f)) {
					ps->set_setting("rendering/clear_color", Variant(Color(f[0], f[1], f[2], 1.0f)));
					changed = true;
				}
				const String filter = ps->get_setting("rendering/texture_filter").as_string();
				ImGui::SetNextItemWidth(ES(340));
				if (ImGui::BeginCombo("Filtre des textures", filter == "nearest" ? "Pixels nets (nearest)" : "Lissé (linear)")) {
					if (ImGui::Selectable("Lissé (linear)", filter != "nearest")) {
						ps->set_setting("rendering/texture_filter", Variant(String("linear")));
						changed = true;
					}
					if (ImGui::Selectable("Pixels nets (nearest)", filter == "nearest")) {
						ps->set_setting("rendering/texture_filter", Variant(String("nearest")));
						changed = true;
					}
					ImGui::EndCombo();
				}
				ImGui::SetItemTooltip("« Pixels nets » convient au pixel art.\nS'applique aux textures chargées ensuite.");
			}

			ImGui::SeparatorText("Physique");
			{
				float gravity = (float)ps->get_setting("physics/gravity").as_float();
				ImGui::SetNextItemWidth(ES(160));
				if (ImGui::InputFloat("Gravité (px/s²)", &gravity, 0, 0, "%.1f")) {
					ps->set_setting("physics/gravity", Variant((double)gravity));
					changed = true;
				}
			}
			edit_int("Pas de physique par seconde", "physics/ticks_per_second", 10, 240);
			edit_bool("Afficher les formes de collision en jeu", "debug/visible_collision_shapes");

			ImGui::SeparatorText("Écran tactile");
			edit_bool("Simuler l'écran tactile avec la souris", "input_devices/pointing/emulate_touch_from_mouse");
			ImGui::SetItemTooltip("Le clic gauche agit comme un doigt : pour essayer sur un ordinateur les\ncommandes tactiles (TouchScreenButton, VirtualJoystick). À décocher avant de publier.");
			edit_bool("Un toucher agit aussi comme un clic", "input_devices/pointing/emulate_mouse_from_touch");
			ImGui::SetItemTooltip("Sur un écran tactile, les boutons de l'interface répondent au doigt.");
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Démarrage", nullptr, settings_tab_request == 1 ? ImGuiTabItemFlags_SetSelected : 0)) {
			_draw_settings_boot_tab(changed);
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Mobile", nullptr, settings_tab_request == 2 ? ImGuiTabItemFlags_SetSelected : 0)) {
			_draw_settings_mobile_tab(changed);
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Personnalisés", nullptr, settings_tab_request == 3 ? ImGuiTabItemFlags_SetSelected : 0)) {
			_draw_settings_custom_tab(changed);
			ImGui::EndTabItem();
		}
		settings_tab_request = -1;

		if (ImGui::BeginTabItem("Chargement automatique")) {
			// Nœuds créés au lancement du jeu, avant la première scène, et gardés d'une scène à
			// l'autre : score, sauvegarde, musique... Les scripts les appellent par leur nom.
			static String new_name;
			static String new_path;
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextDisabled("Un script ou une scène chargé au lancement du jeu et gardé d'une scène à l'autre (score, musique, sauvegarde). Tous les scripts l'appellent par son nom : Partie.score += 1");
			ImGui::PopTextWrapPos();
			ImGui::Spacing();
			String to_remove;
			if (ImGui::BeginTable("##autoloads", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
				ImGui::TableSetupColumn("Nom", ImGuiTableColumnFlags_WidthFixed, ES(150));
				ImGui::TableSetupColumn("Fichier", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed, ES(34));
				ImGui::TableHeadersRow();
				for (const auto &entry : ps->get_all_settings()) {
					if (!str_begins_with(entry.first, "autoload/")) {
						continue;
					}
					ImGui::PushID(entry.first.c_str());
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted(entry.first.c_str() + 9);
					ImGui::TableNextColumn();
					const String path = entry.second.as_string();
					ImGui::TextUnformatted(path.c_str());
					if (!FileAccess::exists(path)) {
						ImGui::SameLine();
						ImGui::TextColored(ImVec4(0.92f, 0.36f, 0.33f, 1.0f), ICON_WARNING "  fichier absent");
					}
					ImGui::TableNextColumn();
					if (ImGui::Button(ICON_TRASH)) {
						to_remove = entry.first;
					}
					ImGui::SetItemTooltip("Retirer ce chargement automatique (le fichier n'est pas supprimé)");
					ImGui::PopID();
				}
				ImGui::EndTable();
			}
			if (!to_remove.empty()) {
				ps->erase_setting(to_remove);
				changed = true;
			}
			ImGui::Spacing();
			ImGui::SetNextItemWidth(ES(150));
			ImGui::InputTextWithHint("##autoload_name", "Nom (ex. Partie)", &new_name);
			ImGui::SameLine();
			ImGui::SetNextItemWidth(ES(280));
			if (ImGui::BeginCombo("##autoload_path", new_path.empty() ? "<script ou scène>" : new_path.c_str())) {
				for (const String &file : fs_files) {
					const String extension = path_get_extension(file);
					if (extension != "mx" && extension != "scn" && Pont::find_language(extension) < 0) {
						continue;
					}
					if (ImGui::Selectable(file.c_str(), file == new_path)) {
						new_path = file;
						if (new_name.empty()) {
							// Nom proposé : celui du fichier, avec une majuscule.
							const size_t slash = file.rfind('/');
							new_name = file.substr(slash + 1, file.rfind('.') - slash - 1);
							if (!new_name.empty() && new_name[0] >= 'a' && new_name[0] <= 'z') {
								new_name[0] = (char)(new_name[0] - 'a' + 'A');
							}
						}
					}
				}
				ImGui::EndCombo();
			}
			ImGui::SameLine();
			// Un nom utilisable dans un script : lettres, chiffres, souligné ; pas un nom du moteur.
			bool valid_name = !new_name.empty() && !(new_name[0] >= '0' && new_name[0] <= '9');
			for (const char c : new_name) {
				valid_name = valid_name && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_');
			}
			const bool taken = valid_name && (ClassDB::class_exists(new_name) || Engine::get_singleton()->has_singleton(new_name));
			ImGui::BeginDisabled(!valid_name || taken || new_path.empty());
			if (ImGui::Button(ICON_PLUS "  Ajouter")) {
				ps->set_setting("autoload/" + new_name, Variant(new_path));
				new_name.clear();
				new_path.clear();
				changed = true;
			}
			ImGui::EndDisabled();
			if (taken) {
				ImGui::TextColored(ImVec4(0.92f, 0.36f, 0.33f, 1.0f), "« %s » est déjà le nom d'une classe ou d'un objet du moteur.", new_name.c_str());
			} else if (!new_name.empty() && !valid_name) {
				ImGui::TextColored(ImVec4(0.92f, 0.36f, 0.33f, 1.0f), "Le nom ne contient que des lettres sans accent, des chiffres et « _ ».");
			}
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Contrôles")) {
			ImGui::TextWrapped("Les actions s'utilisent dans les scripts : Input.is_action_pressed(\"sauter\"), Input.get_axis(\"gauche\", \"droite\")...");
			ImGui::Spacing();
			ImGui::SetNextItemWidth(ES(260));
			const bool entered = ImGui::InputTextWithHint("##new_action", "Nom de la nouvelle action", &new_action_name, ImGuiInputTextFlags_EnterReturnsTrue);
			ImGui::SameLine();
			if (ImGui::Button("Ajouter l'action") || entered) {
				const String name = str_strip(new_action_name);
				if (!str_is_valid_identifier(name)) {
					print_warning("Nom d'action invalide (lettres, chiffres et _ uniquement) : " + name);
				} else if (!InputMap::get_singleton()->has_action(name)) {
					InputMap::get_singleton()->add_action(name);
					_save_input_map();
					new_action_name.clear();
				}
			}
			ImGui::Separator();

			ImGui::BeginChild("##actions", ImVec2(0, 0));
			// Copie : la table peut être modifiée pendant le parcours.
			const std::map<String, std::vector<int>> actions = InputMap::get_singleton()->get_action_map();
			for (const auto &entry : actions) {
				const String &action = entry.first;
				ImGui::PushID(action.c_str());
				const bool open = ImGui::TreeNodeEx("##action", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowOverlap, "%s", action.c_str());
				ImGui::SameLine(ImGui::GetContentRegionAvail().x - 330);
				if (capture_action == action) {
					ImGui::PushStyleColor(ImGuiCol_Button, EditorUI::col(palette.accent, 0.55f));
					if (ImGui::SmallButton("Appuyez sur une touche... (Échap)")) {
						capture_action.clear();
					}
					ImGui::PopStyleColor();
				} else {
					if (ImGui::SmallButton("+ Touche")) {
						capture_action = action;
					}
					ImGui::SameLine();
					if (ImGui::SmallButton("+ Souris")) {
						ImGui::OpenPopup("##mouse");
					}
					if (ImGui::BeginPopup("##mouse")) {
						const std::pair<const char *, int> buttons[] = {
							{ "Bouton gauche", MOUSE_BUTTON_LEFT },
							{ "Bouton droit", MOUSE_BUTTON_RIGHT },
							{ "Bouton du milieu", MOUSE_BUTTON_MIDDLE },
						};
						for (const auto &button : buttons) {
							if (ImGui::MenuItem(button.first)) {
								InputMap::get_singleton()->action_add_code(action, INPUT_CODE_MOUSE_FLAG | button.second);
								_save_input_map();
							}
						}
						ImGui::EndPopup();
					}
					ImGui::SameLine();
					if (ImGui::SmallButton("+ Manette")) {
						ImGui::OpenPopup("##joypad");
					}
					if (ImGui::BeginPopup("##joypad")) {
						std::vector<std::pair<String, int>> joy_codes;
						input_code_get_joy_names(&joy_codes);
						for (const auto &joy : joy_codes) {
							if (joy.first == "JoyLeftX-") {
								ImGui::Separator(); // boutons au-dessus, sticks et gâchettes en dessous
							}
							// Sans le préfixe « Manette : », déjà dit par le bouton.
							if (ImGui::MenuItem(_joy_code_label(joy.second).substr(strlen("Manette : ")).c_str())) {
								InputMap::get_singleton()->action_add_code(action, joy.second);
								_save_input_map();
							}
						}
						ImGui::EndPopup();
					}
					ImGui::SameLine();
					if (ImGui::SmallButton("Supprimer")) {
						InputMap::get_singleton()->erase_action(action);
						_save_input_map();
					}
				}
				if (open) {
					if (entry.second.empty()) {
						ImGui::TextDisabled("Aucune touche assignée.");
					}
					int remove_code = 0;
					for (int code : entry.second) {
						ImGui::PushID(code);
						if (ImGui::SmallButton("x")) {
							remove_code = code;
						}
						ImGui::SameLine();
						ImGui::TextUnformatted(_joy_code_label(code).c_str());
						ImGui::PopID();
					}
					// Zone morte : seulement utile si un stick ou une gâchette est assigné.
					bool has_axis = false;
					for (int code : entry.second) {
						has_axis = has_axis || input_code_is_joy_axis(code);
					}
					if (has_axis && InputMap::get_singleton()->has_action(action)) {
						float deadzone = InputMap::get_singleton()->action_get_deadzone(action);
						ImGui::SetNextItemWidth(160);
						if (ImGui::SliderFloat("Zone morte", &deadzone, 0.0f, 1.0f, "%.2f")) {
							InputMap::get_singleton()->action_set_deadzone(action, deadzone);
						}
						if (ImGui::IsItemDeactivatedAfterEdit()) {
							_save_input_map();
						}
						ImGui::SameLine();
						ImGui::TextDisabled("(en dessous, le stick est ignoré)");
					}
					if (remove_code != 0 && InputMap::get_singleton()->has_action(action)) {
						InputMap::get_singleton()->action_erase_codes(action);
						for (int code : entry.second) {
							if (code != remove_code) {
								InputMap::get_singleton()->action_add_code(action, code);
							}
						}
						_save_input_map();
					}
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
			ImGui::EndChild();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	ImGui::End();

	if (changed) {
		if (ps->save() != OK) {
			print_error("Impossible d'enregistrer les paramètres du projet.");
		}
		_apply_project_settings();
		if (edit_tree) {
			edit_tree->set_viewport_size(Size2((real_t)GLOBAL_GET("display/width").as_int(), (real_t)GLOBAL_GET("display/height").as_int()));
		}
		_update_window_title();
	}
}
