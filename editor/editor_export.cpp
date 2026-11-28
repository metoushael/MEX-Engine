// Export : produit un jeu autonome (exécutable + archive de données .pck).
#include "editor_node.h"

#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/io/pack.h"
#include "core/os/os.h"
#include "core/string/ustring.h"

#include "editor_export.h"
#include "editor_export_tools.h"
#include "editor_icons.gen.h"
#include "editor_ui.h"

#include <SDL.h>

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <filesystem>

namespace fs = std::filesystem;

// Fenêtre « Exporter le jeu » : la liste des préréglages à gauche, les réglages de celui qui
// est choisi à droite (même disposition que la fenêtre d'export de Godot). Les préréglages
// sont enregistrés dans export_presets.cfg dès qu'ils changent.
void EditorNode::_draw_export_dialog() {
	if (!export_open) {
		export_loaded = false;
		return;
	}
	const String project_dir = ProjectSettings::get_singleton()->get_resource_path();
	const String game_name = GLOBAL_GET("application/name").as_string();
	if (!export_loaded) {
		export_presets = EditorExport::load_presets(project_dir);
		export_loaded = true;
		export_selected = export_presets.empty() ? -1 : std::min(std::max(export_selected, 0), (int)export_presets.size() - 1);
	}
	bool changed = false;
	const auto run_export = [&](const std::vector<int> &p_indices) {
		if (scene_root && scene_modified && !scene_path.empty()) {
			_save_scene(scene_path);
		}
		if (script_dirty) {
			_save_script();
		}
		export_message.clear();
		export_failed = false;
		for (int index : p_indices) {
			String message;
			const bool ok = EditorExport::export_preset(project_dir, export_presets[index], message);
			if (ok) {
				print_line(message);
			} else {
				print_error("Export « " + export_presets[index].name + " » : " + message);
				export_failed = true;
			}
			export_message += (export_message.empty() ? "" : "\n") + message;
		}
		fs_dirty = true;
	};

	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(std::min(ES(820), viewport->WorkSize.x - ES(40)), std::min(ES(660), viewport->WorkSize.y - ES(40))), ImGuiCond_Appearing);
	if (ImGui::Begin("Exporter le jeu###Export", &export_open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings)) {
		// Sous les listes : les boutons, puis le compte rendu du dernier export quand il y en a un.
		const float footer = ImGui::GetFrameHeightWithSpacing() + (export_message.empty() ? ES(6) : ES(104));
		// --- Liste des préréglages ---
		ImGui::BeginChild("##presets", ImVec2(ES(230), -footer), ImGuiChildFlags_Borders);
		ImGui::TextDisabled("Préréglages");
		for (int i = 0; i < (int)export_presets.size(); i++) {
			ImGui::PushID(i);
			if (ImGui::Selectable(export_presets[i].name.empty() ? "(sans nom)" : export_presets[i].name.c_str(), export_selected == i)) {
				export_selected = i;
			}
			ImGui::PopID();
		}
		ImGui::Spacing();
		if (ImGui::Button(ICON_PLUS "  Ajouter...", ImVec2(-FLT_MIN, 0))) {
			ImGui::OpenPopup("##add_preset");
		}
		if (ImGui::BeginPopup("##add_preset")) {
			for (const String &platform : EditorExport::get_platforms()) {
				if (ImGui::MenuItem(platform.c_str())) {
					ExportPreset preset = EditorExport::make_preset(platform, game_name);
					// Nom unique : « Linux », « Linux 2 »...
					int suffix = 1;
					const String base = preset.name;
					while (std::any_of(export_presets.begin(), export_presets.end(), [&](const ExportPreset &p) { return p.name == preset.name; })) {
						preset.name = base + " " + itos(++suffix);
					}
					export_presets.push_back(preset);
					export_selected = (int)export_presets.size() - 1;
					changed = true;
				}
			}
			ImGui::EndPopup();
		}
		ImGui::BeginDisabled(export_selected < 0);
		if (ImGui::Button("Supprimer", ImVec2(-FLT_MIN, 0)) && export_selected >= 0) {
			export_presets.erase(export_presets.begin() + export_selected);
			export_selected = std::min(export_selected, (int)export_presets.size() - 1);
			changed = true;
		}
		ImGui::EndDisabled();
		ImGui::Spacing();
		if (ImGui::Button(ICON_DOWNLOAD "  Modèles...", ImVec2(-FLT_MIN, 0))) {
			templates_open = true;
			templates_message.clear();
		}
		ImGui::SetItemTooltip("État des modèles d'exportation, installation d'un paquet « .tpz »");
		ImGui::EndChild();

		// --- Réglages du préréglage choisi ---
		ImGui::SameLine();
		ImGui::BeginChild("##options", ImVec2(0, -footer), ImGuiChildFlags_Borders);
		if (export_selected < 0 || export_selected >= (int)export_presets.size()) {
			ImGui::TextWrapped("Un préréglage décrit un export : système visé, fichier à produire, fichiers à inclure. Ajoutez-en un par système (Windows, Linux, macOS, Web, Android), puis « Exporter » ou « Tout exporter ».");
		} else {
			ExportPreset &preset = export_presets[export_selected];
			const bool macos = preset.platform == "macOS";
			const bool web = preset.platform == EditorExport::get_web_platform();
			const bool android = preset.platform == EditorExport::get_android_platform();
			const bool windows = preset.platform == "Windows Desktop";
			const auto field = [&](const char *p_label, const char *p_id, String &r_value, const char *p_hint = nullptr) {
				ImGui::TextUnformatted(p_label);
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (p_hint) {
					ImGui::InputTextWithHint(p_id, p_hint, &r_value);
				} else {
					ImGui::InputText(p_id, &r_value);
				}
				changed |= ImGui::IsItemDeactivatedAfterEdit();
			};
			field("Nom", "##name", preset.name);
			ImGui::TextDisabled("Système : %s", preset.platform.c_str());
			field(macos ? "Paquet à produire (.app)" : (web ? "Page à produire (.html)" : (android ? "Paquet à produire (.apk)" : "Exécutable à produire")), "##path", preset.export_path);
			ImGui::TextDisabled("Relatif au dossier du projet, ou chemin complet.");
			const String found = EditorExport::find_template(preset.platform);
			field(web ? "Modèle personnalisé (fichier mex-jeu.js)" : (android ? "Modèle personnalisé (fichier mex-jeu.apk)" : "Modèle personnalisé (exécutable mex-jeu du système visé)"), "##template", preset.custom_template, found.empty() ? "introuvable : voir ci-dessous" : found.c_str());
			if (preset.custom_template.empty() && found.empty()) {
				ImGui::PushStyleColor(ImGuiCol_Text, EditorUI::col(palette.warning));
				ImGui::TextWrapped(web ? "Modèle introuvable. Copiez le fichier mex-jeu.js ici :\n%s" : (android ? "Modèle introuvable. Copiez le fichier mex-jeu.apk ici :\n%s" : "Modèle introuvable. Copiez le mex-jeu de ce système ici :\n%s"), EditorExport::get_template_hint(preset.platform).c_str());
				ImGui::PopStyleColor();
				if (ImGui::Button(ICON_DOWNLOAD "  Installer un paquet de modèles...")) {
					templates_open = true;
					templates_message.clear();
				}
			}
			ImGui::Spacing();
			// --- Identité du jeu exporté : nom, version, icône, société ---
			if (ImGui::CollapsingHeader("Nom, version et icône du jeu", ImGuiTreeNodeFlags_DefaultOpen)) {
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextDisabled("Champ vide : la valeur des paramètres du projet est prise (indiquée en gris dans le champ).");
				ImGui::PopTextWrapPos();
				field("Nom du jeu", "##app_name", preset.app_name, EditorExport::get_effective_name(ExportPreset()).c_str());
				field("Version", "##app_version", preset.app_version, EditorExport::get_effective_version(ExportPreset()).c_str());
				const String project_icon = GLOBAL_GET("application/icon").as_string();
				ImGui::TextUnformatted("Icône (image PNG ou JPEG, carrée de préférence)");
				ImGui::SetNextItemWidth(-ES(110));
				ImGui::InputTextWithHint("##app_icon", project_icon.empty() ? "icône de MEX" : project_icon.c_str(), &preset.app_icon);
				changed |= ImGui::IsItemDeactivatedAfterEdit();
				ImGui::SameLine();
				if (ImGui::Button("Choisir...##icon", ImVec2(-FLT_MIN, 0))) {
					const int index = export_selected;
					_open_file_dialog("Icône du jeu exporté", { "png", "jpg", "jpeg" }, false, [this, index](const String &p_path) {
						if (index >= 0 && index < (int)export_presets.size()) {
							export_presets[index].app_icon = p_path;
							EditorExport::save_presets(ProjectSettings::get_singleton()->get_resource_path(), export_presets);
						}
					});
				}
				if (!web) {
					field("Société ou auteur", "##company", preset.company, GLOBAL_GET("application/company").as_string().c_str());
					field("Droits d'auteur", "##copyright", preset.copyright, GLOBAL_GET("application/copyright").as_string().c_str());
				}
				if (windows) {
					field("Description du fichier", "##description", preset.description, EditorExport::get_effective_name(preset).c_str());
					ImGui::PushTextWrapPos(0.0f);
					ImGui::TextDisabled("Windows : l'icône, le nom, la version, la société et les droits sont inscrits dans le fichier .exe (Explorateur, barre des tâches, clic droit > Propriétés > Détails).");
					ImGui::PopTextWrapPos();
				}
			}
			ImGui::Spacing();
			if (android) {
				field("Identifiant de l'application", "##bundle", preset.bundle_identifier, "com.exemple.jeu");
				String reason;
				if (!ExportTools::is_valid_android_package(str_strip(preset.bundle_identifier), &reason)) {
					ImGui::PushStyleColor(ImGuiCol_Text, EditorUI::col(palette.warning));
					ImGui::PushTextWrapPos(0.0f);
					ImGui::Text("Identifiant refusé par Android : %s.", reason.c_str());
					ImGui::PopTextWrapPos();
					ImGui::PopStyleColor();
				} else {
					ImGui::PushTextWrapPos(0.0f);
					ImGui::TextDisabled("Unique à votre jeu et définitif : Android s'en sert pour reconnaître les mises à jour.");
					ImGui::PopTextWrapPos();
				}
				ImGui::TextUnformatted("Numéro de version (entier)");
				ImGui::SetNextItemWidth(ES(140));
				if (ImGui::InputInt("##version_code", &preset.version_code)) {
					preset.version_code = std::max(1, preset.version_code);
				}
				changed |= ImGui::IsItemDeactivatedAfterEdit();
				ImGui::SetItemTooltip("À augmenter à chaque mise à jour : Android refuse d'installer un numéro plus petit\npar-dessus un jeu déjà installé.");
				ImGui::TextUnformatted("Clé de signature (fichier .pem)");
				ImGui::SetNextItemWidth(-ES(230));
				ImGui::InputTextWithHint("##keystore", "clé de mise au point de MEX", &preset.keystore);
				changed |= ImGui::IsItemDeactivatedAfterEdit();
				ImGui::SameLine();
				if (ImGui::Button("Choisir...##key", ImVec2(ES(100), 0))) {
					const int index = export_selected;
					_open_file_dialog("Clé de signature", { "pem" }, false, [this, index](const String &p_path) {
						if (index >= 0 && index < (int)export_presets.size()) {
							export_presets[index].keystore = p_path;
							EditorExport::save_presets(ProjectSettings::get_singleton()->get_resource_path(), export_presets);
						}
					});
				}
				ImGui::SameLine();
				if (ImGui::Button("Créer une clé...", ImVec2(-FLT_MIN, 0))) {
					const int index = export_selected;
					const String author = str_strip(preset.company).empty() ? GLOBAL_GET("application/company").as_string() : str_strip(preset.company);
					const String name = EditorExport::get_effective_name(preset);
					_open_file_dialog("Enregistrer la nouvelle clé de signature", { "pem" }, true, [this, index, author, name](const String &p_path) {
						String path = p_path;
						if (path_get_extension(path) != "pem") {
							path += ".pem";
						}
						if (FileAccess::exists(path)) {
							export_message = "Ce fichier existe déjà : " + path + "\nUne clé ne se remplace pas (les mises à jour du jeu doivent garder la même). Choisissez un autre nom.";
							export_failed = true;
							return;
						}
						String pem, reason;
						if (!ExportTools::create_signing_key(author.empty() ? name : author, name, pem, reason) || FileAccess::write_string(path, pem) != OK) {
							export_message = "La clé n'a pas pu être créée : " + (reason.empty() ? "écriture impossible dans " + path : reason);
							export_failed = true;
							return;
						}
						if (index >= 0 && index < (int)export_presets.size()) {
							export_presets[index].keystore = path;
							EditorExport::save_presets(ProjectSettings::get_singleton()->get_resource_path(), export_presets);
						}
						export_message = "Clé de signature créée : " + path + "\nGardez-en une copie en lieu sûr et ne la publiez pas : sans elle, vous ne pourrez plus mettre à jour un jeu déjà installé.";
						export_failed = false;
						print_line(export_message);
					}, "ma-cle-android.pem");
				}
				ImGui::SetItemTooltip("Crée une clé RSA de 2048 bits et son certificat (valable 30 ans).\nLe calcul prend quelques secondes.");
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextDisabled("Champ vide : le paquet est signé avec la clé de mise au point de MEX, connue de tous. C'est suffisant pour essayer le jeu et le partager ; pour le publier, créez votre clé (hors du dossier du projet) et gardez-la. Le paquet s'installe sur Android 7.0 ou plus récent (téléphones ARM 32 et 64 bits, émulateurs x86-64). L'orientation et les commandes tactiles se règlent dans Projet > Paramètres du projet > Mobile.");
				ImGui::PopTextWrapPos();
			} else if (macos) {
				field("Identifiant du paquet", "##bundle", preset.bundle_identifier, "com.exemple.jeu");
				ImGui::TextDisabled("Le paquet n'est pas signé : au premier lancement, clic droit > Ouvrir.");
			} else if (web) {
				changed |= ImGui::Checkbox("Tout réunir dans la page", &preset.embed_pck);
				ImGui::SetItemTooltip("Cochée : un seul fichier .html, qui s'ouvre d'un double-clic.\nDécochée : la page, le moteur « .js » et l'archive « .pck » ; plus léger à télécharger,\nmais à placer sur un serveur web.");
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextDisabled("Jeux 2D et 3D (WebGL). Les scripts Lua, JavaScript, Python et C# ne fonctionnent pas dans le navigateur.");
				ImGui::PopTextWrapPos();
				const String page_url = EditorExport::get_web_page_url(project_dir, preset);
				ImGui::BeginDisabled(page_url.empty());
				if (ImGui::Button(ICON_PLAY "  Ouvrir dans le navigateur")) {
					if (SDL_OpenURL(page_url.c_str()) != 0) {
						print_error(String("Impossible d'ouvrir le navigateur : ") + SDL_GetError());
					}
				}
				ImGui::EndDisabled();
				if (page_url.empty()) {
					ImGui::SetItemTooltip("Exportez d'abord le jeu avec « Tout réunir dans la page » cochée.");
				} else {
					ImGui::SetItemTooltip("%s", page_url.c_str());
				}
			} else {
				changed |= ImGui::Checkbox("Incorporer l'archive à l'exécutable", &preset.embed_pck);
				ImGui::SetItemTooltip("Cochée : un seul fichier à distribuer.\nDécochée : l'exécutable et une archive « .pck » du même nom, à garder ensemble.");
			}
			ImGui::Spacing();
			field("Fichiers à exclure", "##exclude", preset.exclude_filter, "*.psd, brouillons/*");
			field("Fichiers à inclure quand même", "##include", preset.include_filter, ".notes/*.txt");
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextDisabled("Tout le projet est exporté, sauf les fichiers et dossiers cachés, le dossier « export », les archives .pck et les dossiers qui contiennent un fichier « .mexignore ». Listes séparées par des virgules ; « * » remplace n'importe quelle suite de caractères.");
			ImGui::PopTextWrapPos();
		}
		ImGui::EndChild();

		// --- Actions ---
		ImGui::BeginDisabled(export_selected < 0);
		if (_accent_button("Exporter", ES(140)) && export_selected >= 0) {
			run_export({ export_selected });
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(export_presets.empty());
		if (ImGui::Button("Tout exporter", ImVec2(ES(140), 0))) {
			std::vector<int> all;
			for (int i = 0; i < (int)export_presets.size(); i++) {
				all.push_back(i);
			}
			run_export(all);
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Fermer", ImVec2(ES(120), 0))) {
			export_open = false;
		}
		if (!export_message.empty()) {
			ImGui::BeginChild("##message", ImVec2(0, 0));
			ImGui::PushStyleColor(ImGuiCol_Text, EditorUI::col(export_failed ? palette.error : palette.success));
			ImGui::TextWrapped("%s", export_message.c_str());
			ImGui::PopStyleColor();
			ImGui::EndChild();
		}
	}
	ImGui::End();
	if (changed) {
		if (EditorExport::save_presets(project_dir, export_presets) != OK) {
			print_error("Impossible d'enregistrer " + String(EditorExport::PRESETS_FILE));
		}
		fs_dirty = true;
	}
}
