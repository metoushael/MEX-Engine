// Gestionnaire de projets : la page d'accueil de l'éditeur.
//
// Refonte responsive de la page d'accueil : bibliothèque de projets en liste ou en grille,
// panneau de détails sur grand écran, commandes qui se replient proprement et boîtes de dialogue
// adaptées aux petites fenêtres. Les couleurs restent issues du thème de l'éditeur.
// « MEX » reste placé sous le logo ; chaque projet conserve une silhouette de dossier cohérente.
#include "editor_node.h"

#include "core/config/project_settings.h"
#include "core/io/config_file.h"
#include "core/io/file_access.h"
#include "core/string/ustring.h"
#include "editor_project_icon.h"
#include "main/mex_logo.gen.h"
#include "editor_ui.h"
#include "scene/resources/texture.h"
#include "servers/display_server.h"
#include "servers/rendering_server.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "misc/cpp/imgui_stdlib.h"

#include <SDL.h>

#include <algorithm>
#include <ctime>
#include <filesystem>

namespace {

using EditorUI::col;
using EditorUI::u32;

// ---------------------------------------------------------------------------
// Helpers (logique indépendante du rendu)
// ---------------------------------------------------------------------------

bool _is_project_dir(const String &p_dir) {
	return !p_dir.empty() && FileAccess::exists(path_join(p_dir, ProjectSettings::PROJECT_FILE));
}

// Chemin absolu, simplifié, avec des « / ».
String _absolute(const String &p_path) {
	namespace fs = std::filesystem;
	std::error_code ec;
	const fs::path abs = fs::absolute(fs::u8path(p_path.empty() ? "." : p_path), ec);
	if (ec) {
		return p_path;
	}
	String result = str_replace(abs.lexically_normal().string(), "\\", "/");
	while (result.size() > 1 && result.back() == '/' && !(result.size() == 3 && result[1] == ':')) {
		result.pop_back();
	}
	return result;
}

String _file_uri(const String &p_path) {
	const String path = _absolute(p_path);
	std::string uri = "file://";
	if (path.empty() || path[0] != '/') {
		uri += '/';
	}
	static const char hex[] = "0123456789ABCDEF";
	for (unsigned char c : path) {
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == ':' || c == '-' || c == '_' || c == '.' || c == '~') {
			uri += (char)c;
		} else {
			uri += '%';
			uri += hex[c >> 4];
			uri += hex[c & 0x0F];
		}
	}
	return uri;
}

String _home_dir() {
	for (const char *name : { "HOME", "USERPROFILE" }) {
		if (const char *value = SDL_getenv(name)) {
			if (*value) {
				return _absolute(value);
			}
		}
	}
	return _absolute(".");
}

String _relative_date(int64_t p_time) {
	if (p_time <= 0) {
		return "jamais";
	}
	const time_t t = (time_t)p_time;
	const time_t now = time(nullptr);
	const double diff = difftime(now, t);
	if (diff < 60.0) {
		return "à l'instant";
	}
	if (diff < 3600.0) {
		return vformat("%ld min", (long)(diff / 60.0));
	}
	if (diff < 86400.0) {
		return vformat("%ld h", (long)(diff / 3600.0));
	}
	if (diff < 86400.0 * 7) {
		return vformat("%ld j", (long)(diff / 86400.0));
	}
	const struct tm *lt = localtime(&t);
	if (lt) {
		return vformat("%02d/%02d/%04d", lt->tm_mday, lt->tm_mon + 1, lt->tm_year + 1900);
	}
	return "";
}

ImTextureID _tex(const Ref<Texture2D> &p_texture) {
	if (p_texture.is_null()) {
		return ImTextureID(0);
	}
	return (ImTextureID)(intptr_t)RenderingServer::get_singleton()->texture_get_native(p_texture->get_rid());
}

void _text_ellipsis(ImDrawList *p_dl, const ImVec2 &p_pos, ImU32 p_color, const String &p_text, float p_max_width) {
	if (p_max_width <= 0.0f || p_text.empty()) {
		return;
	}
	const char *begin = p_text.c_str();
	const char *end = begin + p_text.size();
	if (ImGui::CalcTextSize(begin, end).x <= p_max_width) {
		p_dl->AddText(p_pos, p_color, begin, end);
		return;
	}
	const float dots = ImGui::CalcTextSize("...").x;
	if (p_max_width < dots) {
		return;
	}
	// Les chemins sont coupés par le début : la fin (le nom du dossier) est la partie utile.
	const char *start = begin;
	while (start < end && ImGui::CalcTextSize(start, end).x + dots > p_max_width) {
		start++;
		while (start < end && ((unsigned char)*start & 0xC0) == 0x80) {
			start++; // ne coupe pas un caractère UTF-8 en deux
		}
	}
	p_dl->AddText(p_pos, p_color, "...");
	p_dl->AddText(ImVec2(p_pos.x + dots, p_pos.y), p_color, start, end);
}

} // namespace

// Dessine le logo MEX et le mot-symbole « MEX » EN DESSOUS du logo.
// Toutes les couleurs viennent de la palette du thème.
void EditorNode::_pm_draw_brand_header(ImDrawList *p_bg, const ImVec2 &p_logo_pos, float p_logo_size, float p_header_h) {
	if (logo.is_valid()) {
		const ImVec2 logo_end(p_logo_pos.x + p_logo_size, p_logo_pos.y + p_logo_size);
		p_bg->AddImage(_tex(logo), p_logo_pos, logo_end, ImVec2(0, 0), ImVec2(1, 1), u32(palette.text));
	}
	// « MEX » en dessous du logo.
	ImGui::PushFont(nullptr, ES(13));
	const ImVec2 ts = ImGui::CalcTextSize("MEX");
	const float text_x = p_logo_pos.x + (p_logo_size - ts.x) * 0.5f;
	const float text_y = p_logo_pos.y + p_logo_size + ES(2);
	p_bg->AddText(ImVec2(text_x, text_y), u32(palette.text_dim), "MEX");
	ImGui::PopFont();
}

// ---------------------------------------------------------------------------
// Liste des projets
// ---------------------------------------------------------------------------
EditorNode::ProjectEntry *EditorNode::_pm_find(const String &p_path) {
	for (ProjectEntry &project : pm_projects) {
		if (project.path == p_path) {
			return &project;
		}
	}
	return nullptr;
}

void EditorNode::_pm_refresh(ProjectEntry &p_project) {
	p_project.missing = !_is_project_dir(p_project.path);
	p_project.name = path_get_file(p_project.path);
	p_project.description.clear();
	p_project.main_scene.clear();
	if (p_project.missing) {
		return;
	}
	ConfigFile config;
	if (config.load(path_join(p_project.path, ProjectSettings::PROJECT_FILE)) != OK) {
		return;
	}
	const String name = config.get_value("application", "name", Variant(String())).as_string();
	if (!name.empty()) {
		p_project.name = name;
	}
	p_project.description = config.get_value("application", "description", Variant(String())).as_string();
	p_project.main_scene = config.get_value("application", "main_scene", Variant(String())).as_string();
	p_project.width = (int)config.get_value("display", "width", Variant(1152)).as_int();
	p_project.height = (int)config.get_value("display", "height", Variant(648)).as_int();
}

EditorNode::ProjectEntry *EditorNode::_pm_add(const String &p_path, bool p_force, bool p_demo) {
	const String path = _absolute(p_path);
	if (ProjectEntry *existing = _pm_find(path)) {
		return existing;
	}
	if (!p_force && std::find(pm_removed.begin(), pm_removed.end(), path) != pm_removed.end()) {
		return nullptr;
	}
	pm_removed.erase(std::remove(pm_removed.begin(), pm_removed.end(), path), pm_removed.end());
	ProjectEntry project;
	project.path = path;
	project.demo = p_demo;
	_pm_refresh(project);
	pm_projects.push_back(project);
	return &pm_projects.back();
}

// Ajoute les projets trouvés dans p_dir et ses sous-dossiers (p_depth niveaux).
int EditorNode::_pm_scan(const String &p_dir, int p_depth, bool p_demo) {
	if (!FileAccess::dir_exists(p_dir)) {
		return 0;
	}
	if (_is_project_dir(p_dir)) {
		const size_t before = pm_projects.size();
		ProjectEntry *project = _pm_add(p_dir, p_depth >= 100, p_demo);
		if (project && p_demo) {
			project->demo = true;
		}
		return pm_projects.size() > before ? 1 : 0;
	}
	if (p_depth % 100 <= 0) {
		return 0;
	}
	int found = 0;
	std::vector<String> dirs;
	FileAccess::list_dir(p_dir, nullptr, &dirs);
	for (const String &dir : dirs) {
		if (dir.empty() || dir[0] == '.' || dir == "build" || dir == "node_modules") {
			continue;
		}
		found += _pm_scan(path_join(p_dir, dir), p_depth - 1, p_demo);
	}
	return found;
}

void EditorNode::_pm_load_list() {
	pm_projects.clear();
	pm_removed.clear();
	const String file = prefs_dir + "projects.cfg";
	ConfigFile config;
	if (!prefs_dir.empty() && FileAccess::exists(file) && config.load(file) == OK) {
		std::vector<String> sections;
		config.get_sections(&sections);
		for (const String &section : sections) {
			const String path = config.get_value(section, "chemin", Variant(String())).as_string();
			if (path.empty()) {
				continue;
			}
			if (section.rfind("retire", 0) == 0) {
				pm_removed.push_back(path);
				continue;
			}
			if (_pm_find(path)) {
				continue;
			}
			ProjectEntry project;
			project.path = path;
			project.favorite = config.get_value(section, "favori", Variant(false)).as_bool();
			project.demo = config.get_value(section, "demo", Variant(false)).as_bool();
			project.last_opened = config.get_value(section, "ouvert", Variant(0)).as_int();
			_pm_refresh(project);
			pm_projects.push_back(project);
		}
		pm_sort = (int)config.get_value("affichage", "tri", Variant(0)).as_int();
		pm_layout = (int)config.get_value("affichage", "disposition", Variant(0)).as_int();
	}

	std::vector<String> roots = { ".", "projects", "../projects", "../../projects" };
	if (char *base = SDL_GetBasePath()) {
		roots.push_back(path_join(base, "projects"));
		roots.push_back(path_join(base, "../projects"));
		roots.push_back(path_join(base, "../../projects"));
		SDL_free(base);
	}
	for (const String &root : roots) {
		const bool is_demo_root = FileAccess::dir_exists(root) && path_get_file(_absolute(root)) == "projects";
		_pm_scan(root, 1, is_demo_root);
		if (pm_new_parent.empty() && FileAccess::dir_exists(root) && path_get_file(_absolute(root)) == "projects") {
			pm_new_parent = _absolute(root);
		}
	}
	if (pm_new_parent.empty()) {
		pm_new_parent = path_join(_home_dir(), "ProjetsMEX");
	}
}

void EditorNode::_pm_save_list() {
	if (prefs_dir.empty()) {
		return;
	}
	ConfigFile config;
	config.set_value("affichage", "tri", Variant(pm_sort));
	config.set_value("affichage", "disposition", Variant(pm_layout));
	int index = 0;
	for (const ProjectEntry &project : pm_projects) {
		const String section = vformat("projet_%03d", index++);
		config.set_value(section, "chemin", Variant(project.path));
		config.set_value(section, "favori", Variant(project.favorite));
		config.set_value(section, "demo", Variant(project.demo));
		config.set_value(section, "ouvert", Variant((int64_t)project.last_opened));
	}
	index = 0;
	for (const String &path : pm_removed) {
		config.set_value(vformat("retire_%03d", index++), "chemin", Variant(path));
	}
	config.save(prefs_dir + "projects.cfg");
}

// ---------------------------------------------------------------------------
// Création d'un projet
// ---------------------------------------------------------------------------
bool EditorNode::_create_project(const String &p_dir, const String &p_name, int p_template) {
	if (_is_project_dir(p_dir)) {
		pm_error = "Un projet existe déjà dans : " + p_dir;
		return false;
	}
	if (FileAccess::dir_exists(p_dir)) {
		std::vector<String> files, dirs;
		FileAccess::list_dir(p_dir, &files, &dirs);
		if (!files.empty() || !dirs.empty()) {
			pm_error = "Le dossier n'est pas vide : " + p_dir;
			return false;
		}
	} else if (FileAccess::make_dir_recursive(p_dir) != OK) {
		pm_error = "Impossible de créer le dossier : " + p_dir;
		return false;
	}
	// Logo du projet, comme l'icon.svg que Godot place dans chaque nouveau projet : il sert
	// sur la page d'accueil et d'icône à la fenêtre du jeu. Remplacez le fichier par le vôtre.
	const bool has_icon = FileAccess::write_bytes(path_join(p_dir, "icon.png"), std::vector<uint8_t>(MEX_ICON_PNG, MEX_ICON_PNG + MEX_ICON_PNG_SIZE)) == OK;
	String project = "; Projet MEX\n\n[application]\nname = \"" + str_c_escape(p_name) + "\"\n";
	if (has_icon) {
		project += "icon = \"res://icon.png\"\n";
	}
	String scene;
	if (p_template == 1) {
		project += "main_scene = \"res://principale.scn\"\n\n[rendering]\nclear_color = Color(0.13, 0.15, 0.24, 1)\n";
		scene = "[mex_scene format=1]\n\n"
			"[node name=\"Principale\" type=\"Node2D\"]\n\n"
			"[node name=\"Camera\" type=\"Camera2D\" parent=\".\"]\n"
			"position = Vector2(576, 324)\n\n"
			"[node name=\"Interface\" type=\"CanvasLayer\" parent=\".\"]\n\n"
			"[node name=\"Titre\" type=\"Label\" parent=\"Interface\"]\n"
			"offset_left = 40.0\noffset_top = 32.0\noffset_right = 900.0\noffset_bottom = 90.0\n"
			"text = \"" + str_c_escape(p_name) + "\"\nfont_size = 40\nfont_color = Color(1, 0.48, 0, 1)\n";
	} else if (p_template == 2) {
		project += "main_scene = \"res://principale.scn\"\n";
		scene = "[mex_scene format=1]\n\n"
			"[sub_resource type=\"Environment\" id=\"1\"]\nbackground_mode = 1\nambient_light_energy = 0.45\n\n"
			"[sub_resource type=\"PlaneMesh\" id=\"2\"]\n\n"
			"[sub_resource type=\"StandardMaterial3D\" id=\"3\"]\nalbedo_color = Color(0.42, 0.58, 0.40, 1)\nroughness = 0.9\n\n"
			"[sub_resource type=\"BoxMesh\" id=\"4\"]\n\n"
			"[sub_resource type=\"StandardMaterial3D\" id=\"5\"]\nalbedo_color = Color(1, 0.48, 0, 1)\nroughness = 0.45\n\n"
			"[node name=\"Principale\" type=\"Node3D\"]\n\n"
			"[node name=\"Environnement\" type=\"WorldEnvironment\" parent=\".\"]\nenvironment = SubResource(\"1\")\n\n"
			"[node name=\"Soleil\" type=\"DirectionalLight3D\" parent=\".\"]\nposition = Vector3(0, 8, 0)\nrotation_degrees = Vector3(-50, 35, 0)\nshadow_enabled = true\n\n"
			"[node name=\"Camera\" type=\"Camera3D\" parent=\".\"]\nposition = Vector3(0, 2.6, 6.5)\nrotation_degrees = Vector3(-18, 0, 0)\ncurrent = true\n\n"
			"[node name=\"Sol\" type=\"MeshInstance3D\" parent=\".\"]\nscale = Vector3(12, 1, 12)\nmesh = SubResource(\"2\")\nmaterial_override = SubResource(\"3\")\n\n"
			"[node name=\"Cube\" type=\"MeshInstance3D\" parent=\".\"]\nposition = Vector3(0, 0.5, 0)\nrotation_degrees = Vector3(0, 30, 0)\nmesh = SubResource(\"4\")\nmaterial_override = SubResource(\"5\")\n";
	}
	if (FileAccess::write_string(path_join(p_dir, ProjectSettings::PROJECT_FILE), project) != OK) {
		pm_error = "Impossible d'écrire le fichier du projet dans : " + p_dir;
		return false;
	}
	if (!scene.empty() && FileAccess::write_string(path_join(p_dir, "principale.scn"), scene) != OK) {
		pm_error = "Impossible d'écrire la scène de départ dans : " + p_dir;
		return false;
	}
	return true;
}

// ---------------------------------------------------------------------------
// Sélecteur de dossier
// ---------------------------------------------------------------------------
void EditorNode::_browse_dir(const String &p_title, const String &p_start, std::function<void(const String &)> p_callback) {
	dir_browser.open_request = true;
	dir_browser.title = p_title;
	String start = p_start.empty() ? _home_dir() : _absolute(p_start);
	for (int i = 0; i < 32 && !FileAccess::dir_exists(start); i++) {
		const String parent = path_get_base_dir(start);
		if (parent.empty() || parent == start) {
			start = _home_dir();
			break;
		}
		start = parent;
	}
	dir_browser.current = start;
	dir_browser.dirty = true;
	dir_browser.callback = std::move(p_callback);
}

void EditorNode::_draw_dir_browser() {
	DirBrowser &b = dir_browser;
	if (b.open_request) {
		b.open_request = false;
		ImGui::OpenPopup("###DirBrowser");
	}
	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(EditorUI::dialog_size(640, 520), ImGuiCond_Appearing);
	bool open = true;
	const String title = String(ICON_FOLDER_OPEN "  ") + b.title + "###DirBrowser";
	if (!ImGui::BeginPopupModal(title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings)) {
		return;
	}
	if (b.dirty) {
		b.dirty = false;
		b.dirs.clear();
		FileAccess::list_dir(b.current, nullptr, &b.dirs);
		b.dirs.erase(std::remove_if(b.dirs.begin(), b.dirs.end(), [](const String &d) { return d.empty() || d[0] == '.' || d[0] == '$'; }), b.dirs.end());
		std::sort(b.dirs.begin(), b.dirs.end(), [](const String &a, const String &c) { return str_to_lower(a) < str_to_lower(c); });
		b.typed = b.current;
		b.is_project = _is_project_dir(b.current);
	}
	auto go = [&](const String &p_dir) {
		if (FileAccess::dir_exists(p_dir)) {
			b.current = _absolute(p_dir);
			b.dirty = true;
		}
	};

	const String parent = path_get_base_dir(b.current);
	ImGui::BeginDisabled(parent.empty() || parent == b.current);
	if (ImGui::Button(ICON_ARROW_UP)) {
		go(parent);
	}
	ImGui::EndDisabled();
	ImGui::SetItemTooltip("Dossier parent");
	ImGui::SameLine();
	if (ImGui::Button(ICON_HOME)) {
		go(_home_dir());
	}
	ImGui::SetItemTooltip("Dossier personnel");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(-FLT_MIN);
	if (ImGui::InputText("##path", &b.typed, ImGuiInputTextFlags_EnterReturnsTrue)) {
		go(b.typed);
	}
#ifdef _WIN32
	for (char letter = 'A'; letter <= 'Z'; letter++) {
		const String drive = String(1, letter) + ":/";
		if (FileAccess::dir_exists(drive)) {
			if (ImGui::SmallButton((String(ICON_HARD_DRIVE " ") + String(1, letter) + ":").c_str())) {
				go(drive);
			}
			ImGui::SameLine();
		}
	}
	ImGui::NewLine();
#endif

	const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y + (b.is_project ? ImGui::GetTextLineHeightWithSpacing() : 0.0f);
	ImGui::PushStyleColor(ImGuiCol_ChildBg, col(palette.frame));
	ImGui::BeginChild("##dirs", ImVec2(0, -footer), ImGuiChildFlags_Borders);
	String enter;
	if (b.dirs.empty()) {
		ImGui::TextDisabled("Ce dossier ne contient aucun sous-dossier.");
	}
	for (const String &dir : b.dirs) {
		const String full = path_join(b.current, dir);
		const bool project = _is_project_dir(full);
		ImGui::PushStyleColor(ImGuiCol_Text, col(project ? palette.accent : palette.folder));
		ImGui::TextUnformatted(project ? ICON_ROCKET : ICON_FOLDER);
		ImGui::PopStyleColor();
		ImGui::SameLine();
		if (ImGui::Selectable(dir.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_NoAutoClosePopups)) {
			enter = full;
		}
		if (project) {
			ImGui::SameLine();
			ImGui::TextDisabled("projet MEX");
		}
	}
	ImGui::EndChild();
	ImGui::PopStyleColor();
	if (!enter.empty()) {
		go(enter);
	}

	if (b.is_project) {
		ImGui::TextColored(col(palette.accent), ICON_ROCKET "  Ce dossier contient un projet MEX");
	}
	const float spacing = ImGui::GetStyle().ItemSpacing.x;
	const float avail_w = ImGui::GetContentRegionAvail().x;
	const float button_w = std::min(ES(150), std::max(1.0f, (avail_w - spacing) * 0.5f));
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, avail_w - button_w * 2.0f - spacing));
	if (ImGui::Button("Annuler", ImVec2(button_w, 0)) || !open) {
		ImGui::CloseCurrentPopup();
	}
	ImGui::SameLine();
	if (_accent_button("Choisir ce dossier", button_w)) {
		const String chosen = b.current;
		auto callback = b.callback;
		ImGui::CloseCurrentPopup();
		if (callback) {
			_defer([callback, chosen]() { callback(chosen); });
		}
	}
	ImGui::EndPopup();
}

// ---------------------------------------------------------------------------
// Projet — carte de la bibliothèque, pensée pour rester lisible à toute largeur.
// ---------------------------------------------------------------------------
void EditorNode::_pm_open_project(const String &p_path, bool p_run) {
	const String target = p_path;
	_defer([this, target, p_run]() {
		pm_play_after_open = p_run;
		if (!_open_project(target)) {
			pm_play_after_open = false;
		}
	});
}

void EditorNode::_pm_remove_project(const String &p_path) {
	const String target = p_path;
	_defer([this, target]() {
		if (std::find(pm_removed.begin(), pm_removed.end(), target) == pm_removed.end()) {
			pm_removed.push_back(target);
		}
		pm_projects.erase(std::remove_if(pm_projects.begin(), pm_projects.end(), [&target](const ProjectEntry &p_project) {
			return p_project.path == target;
		}), pm_projects.end());
		if (pm_selected == target) {
			pm_selected.clear();
		}
		pm_error.clear();
		_pm_save_list();
	});
}

void EditorNode::_draw_project_folder(ProjectEntry &p_project, const ImVec2 &p_size, bool p_grid) {
	const ImGuiStyle &style = ImGui::GetStyle();
	const ImVec2 size(std::max(1.0f, p_size.x), std::max(1.0f, p_size.y));
	const float pad = ES(12);
	const float gap = ES(8);
	const float action_w = p_grid ? std::min(ES(104), std::max(ES(36), size.x - pad * 2.0f)) : (size.x >= ES(540) ? ES(104) : ES(36));
	const float action_h = ImGui::GetFrameHeight();
	const float star_w = std::min(ES(32), std::max(ES(24), size.x - pad * 2.0f));
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	const ImVec2 end(pos.x + size.x, pos.y + size.y);
	ImDrawList *dl = ImGui::GetWindowDrawList();

	ImGui::PushID(p_project.path.c_str());
	ImGui::SetNextItemAllowOverlap();
	const bool clicked = ImGui::InvisibleButton("##project", size);
	const bool hovered = ImGui::IsItemHovered();
	if (clicked) {
		pm_selected = p_project.path;
		if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !p_project.missing) {
			_pm_open_project(p_project.path);
		}
	}
	const bool selected = pm_selected == p_project.path;

	if (ImGui::BeginPopupContextItem("##project_context")) {
		pm_selected = p_project.path;
		const String target = p_project.path;
		if (ImGui::MenuItem(ICON_EDIT "  Ouvrir dans l'éditeur", nullptr, false, !p_project.missing)) {
			_pm_open_project(target);
		}
		if (ImGui::MenuItem(ICON_PLAY "  Exécuter le jeu", nullptr, false, !p_project.missing && !p_project.main_scene.empty())) {
			_pm_open_project(target, true);
		}
		if (ImGui::MenuItem(ICON_FOLDER_OPEN "  Afficher le dossier", nullptr, false, !p_project.missing)) {
			const String uri = _file_uri(target);
			if (SDL_OpenURL(uri.c_str()) != 0) {
				pm_error = "Impossible d'ouvrir le dossier : " + target;
			}
		}
		if (ImGui::MenuItem(ICON_COPY "  Copier le chemin")) {
			ImGui::SetClipboardText(target.c_str());
		}
		ImGui::Separator();
		if (ImGui::MenuItem(ICON_RENAME "  Renommer", nullptr, false, !p_project.missing)) {
			pm_new_name = p_project.name;
			pm_dialog = PM_DIALOG_RENAME;
			pm_dialog_open_request = true;
			pm_error.clear();
		}
		if (ImGui::MenuItem(ICON_TRASH "  Retirer de la liste")) {
			_pm_remove_project(target);
		}
		ImGui::EndPopup();
	}

	// Une surface simple et claire remplace le grand bloc sombre : état sélectionné lisible,
	// survol discret, contour cohérent avec le thème courant.
	const float rounding = std::min(ES(10), style.FrameRounding + ES(4));
	const ImU32 surface = u32(selected ? palette.accent : (hovered ? palette.bg_light : palette.frame), selected ? (palette.dark ? 0.15f : 0.12f) : (hovered ? 0.48f : 1.0f));
	dl->AddRectFilled(pos, end, surface, rounding);
	dl->AddRect(pos, end, u32(selected ? palette.accent : palette.border, selected ? 0.95f : (hovered ? 0.88f : 0.65f)), rounding, 0, selected ? std::max(1.0f, ES(1.5f)) : 1.0f);

	// Icône de dossier : l'interface garde la même silhouette même si le projet possède
	// sa propre icône. L'état manquant est signalé sans masquer le chemin.
	const float icon_size = p_grid ? ES(34) : ES(32);
	const ImVec2 icon_pos(pos.x + pad, pos.y + pad);
	ImGui::PushFont(nullptr, icon_size);
	const ImVec2 icon_text = ImGui::CalcTextSize(ICON_FOLDER);
	dl->AddText(ImVec2(icon_pos.x + (icon_size - icon_text.x) * 0.5f, icon_pos.y + (icon_size - icon_text.y) * 0.5f), u32(p_project.missing ? palette.warning : palette.folder), ICON_FOLDER);
	ImGui::PopFont();

	// Favori, placé dans un coin réservé et jamais au-dessus du nom.
	{
		const ImVec2 star_pos(end.x - pad - star_w, pos.y + pad * 0.6f);
		ImGui::SetCursorScreenPos(star_pos);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col(palette.bg_light, 0.8f));
		ImGui::PushStyleColor(ImGuiCol_Text, col(p_project.favorite ? palette.warning : palette.text_dim, p_project.favorite ? 1.0f : 0.72f));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(4), ES(2)));
		if (ImGui::Button(ICON_STAR "##favorite", ImVec2(star_w, 0))) {
			p_project.favorite = !p_project.favorite;
			_pm_save_list();
		}
		ImGui::SetItemTooltip(p_project.favorite ? "Retirer des favoris" : "Ajouter aux favoris");
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(3);
	}

	const float action_right = end.x - pad;
	const float text_x = icon_pos.x + icon_size + ES(12);
	const float text_right = action_right - std::max(action_w, star_w) - gap;
	const float text_w = std::max(0.0f, text_right - text_x);
	const float normal_title_size = style.FontSizeBase * (p_grid ? 1.08f : 1.12f);

	if (p_grid) {
		ImGui::PushFont(nullptr, normal_title_size);
		const float title_h = ImGui::GetTextLineHeight();
		const float title_y = pos.y + ES(57);
		_text_ellipsis(dl, ImVec2(pos.x + pad, title_y), u32(p_project.missing ? palette.text_dim : palette.text), p_project.name, std::max(0.0f, size.x - pad * 2.0f - star_w));
		ImGui::PopFont();

		ImGui::PushFont(nullptr, style.FontSizeBase * 0.82f);
		const float path_y = title_y + title_h + ES(4);
		const String subtitle = p_project.missing ? String("Introuvable · ") + p_project.path : p_project.path;
		_text_ellipsis(dl, ImVec2(pos.x + pad, path_y), u32(p_project.missing ? palette.warning : palette.text_dim), subtitle, std::max(0.0f, size.x - pad * 2.0f));
		const String meta = p_project.missing ? String("Projet indisponible") : _relative_date(p_project.last_opened) + (p_project.width > 0 && p_project.height > 0 ? String("  ·  ") + itos(p_project.width) + " × " + itos(p_project.height) : String());
		const float meta_y = end.y - pad - ImGui::GetTextLineHeight();
		const float meta_w = std::max(0.0f, size.x - pad * 2.0f - action_w - gap);
		_text_ellipsis(dl, ImVec2(pos.x + pad, meta_y), u32(p_project.missing ? palette.warning : palette.text_dim), meta, meta_w);
		ImGui::PopFont();
	} else {
		ImGui::PushFont(nullptr, normal_title_size);
		const float title_h = ImGui::GetTextLineHeight();
		const float title_y = pos.y + ES(13);
		_text_ellipsis(dl, ImVec2(text_x, title_y), u32(p_project.missing ? palette.text_dim : palette.text), p_project.name, text_w);
		ImGui::PopFont();

		ImGui::PushFont(nullptr, style.FontSizeBase * 0.82f);
		const float path_y = title_y + title_h + ES(3);
		const String subtitle = p_project.missing ? String("Introuvable · ") + p_project.path : p_project.path;
		_text_ellipsis(dl, ImVec2(text_x, path_y), u32(p_project.missing ? palette.warning : palette.text_dim), subtitle, text_w);
		const String meta = p_project.missing ? String("Projet indisponible") : _relative_date(p_project.last_opened) + (p_project.width > 0 && p_project.height > 0 ? String("  ·  ") + itos(p_project.width) + " × " + itos(p_project.height) : String());
		const float meta_y = end.y - pad - ImGui::GetTextLineHeight();
		_text_ellipsis(dl, ImVec2(text_x, meta_y), u32(p_project.missing ? palette.warning : palette.text_dim), meta, text_w);
		ImGui::PopFont();
	}

	// L'action est dans sa propre zone et possède une largeur réservée : elle ne peut plus
	// recouvrir le nom, le chemin ou les métadonnées, même en fenêtre étroite.
	if (!p_project.missing) {
		const ImVec2 button_pos(action_right - action_w, end.y - pad - action_h);
		ImGui::SetCursorScreenPos(button_pos);
		if (action_w < ES(84)) {
			if (ImGui::Button(ICON_EDIT "##open", ImVec2(action_w, 0))) {
				_pm_open_project(p_project.path);
			}
		} else if (size.x < ES(540) && !p_grid) {
			if (ImGui::Button(ICON_EDIT "##open", ImVec2(action_w, 0))) {
				_pm_open_project(p_project.path);
			}
		} else {
			if (ImGui::Button(ICON_EDIT "  Ouvrir##open", ImVec2(action_w, 0))) {
				_pm_open_project(p_project.path);
			}
		}
		ImGui::SetItemTooltip("Ouvrir ce projet dans l'éditeur");
	}

	// Remet le curseur à la fin de la carte pour garder une pile de lignes parfaitement
	// prévisible, indépendamment des boutons dessinés dans la carte.
	ImGui::SetCursorScreenPos(ImVec2(pos.x, end.y + ES(8)));
	ImGui::Dummy(ImVec2(0, 0));
	ImGui::PopID();
}

// ---------------------------------------------------------------------------
// Interface — page d'accueil du gestionnaire de projets
// ---------------------------------------------------------------------------
void EditorNode::_draw_project_manager() {
	if (!pm_scanned) {
		pm_scanned = true;
		_pm_load_list();
		DisplayServer::get_singleton()->window_set_title("MEX - Gestionnaire de projets");
	}

	const ImGuiStyle &style = ImGui::GetStyle();
	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	const bool compact_vertical = viewport->Size.y < ES(600);
	const float header_h = ES(compact_vertical ? 62 : 76);
	const float outer = ES(28);
	const float content_w = std::max(1.0f, viewport->Size.x - outer * 2.0f);
	const ImVec2 window_pos = viewport->Pos;
	const float window_w = viewport->Size.x;
	const float window_h = viewport->Size.y;

	ImGui::SetNextWindowPos(viewport->Pos);
	ImGui::SetNextWindowSize(viewport->Size);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::Begin("###ProjectManager", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);
	ImGui::PopStyleVar(3);

	ImDrawList *bg = ImGui::GetWindowDrawList();
	const ImVec2 window_end(window_pos.x + window_w, window_pos.y + window_h);
	bg->AddRectFilled(window_pos, window_end, u32(palette.bg));
	bg->AddRectFilled(window_pos, ImVec2(window_end.x, window_pos.y + header_h), u32(palette.bg_dark));
	bg->AddLine(ImVec2(window_pos.x, window_pos.y + header_h), ImVec2(window_end.x, window_pos.y + header_h), u32(palette.border));

	// Marque, navigation et commandes de fenêtre — une seule bande de hauteur fixe.
	const float logo_size = ES(compact_vertical ? 32 : 38);
	const ImVec2 logo_pos(window_pos.x + ES(20), window_pos.y + ES(compact_vertical ? 4 : 7));
	_pm_draw_brand_header(bg, logo_pos, logo_size, header_h);
	const float tabs_x = ES(96);
	const float tab_y = compact_vertical ? ES(12) : ES(18);
	const float tab_w = ES(142);
	const char *views[] = { "Mes projets", "Projets démo" };
	const float window_buttons_w = _get_window_buttons_width();
	const bool compact_nav = window_w < ES(790);
	const float safe_right = window_w - ES(18) - window_buttons_w;
	float tabs_end = tabs_x;
	if (!compact_nav) {
		for (int i = 0; i < 2; i++) {
			ImGui::SetCursorPos(ImVec2(tabs_x + i * (tab_w + ES(6)), tab_y));
			const bool active = pm_view == i;
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(12), ES(compact_vertical ? 6 : 8)));
			ImGui::PushStyleColor(ImGuiCol_Button, col(active ? palette.accent : palette.bg_dark, active ? 0.16f : 0.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col(palette.bg_light, 0.50f));
			ImGui::PushStyleColor(ImGuiCol_Text, col(active ? palette.accent : palette.text_dim));
			if (ImGui::Button(views[i], ImVec2(tab_w, 0))) {
				pm_view = i;
			}
			const ImVec2 item_min = ImGui::GetItemRectMin();
			const ImVec2 item_max = ImGui::GetItemRectMax();
			if (active) {
				bg->AddRectFilled(ImVec2(item_min.x + ES(12), item_max.y - ES(2)), ImVec2(item_max.x - ES(12), item_max.y), u32(palette.accent), ES(1));
			}
			ImGui::PopStyleColor(3);
			ImGui::PopStyleVar();
			tabs_end = tabs_x + (i + 1) * tab_w + i * ES(6);
		}
	} else {
		const float nav_x_min = ES(68);
		const float nav_w = std::max(1.0f, std::min(ES(170), safe_right - nav_x_min));
		ImGui::SetCursorPos(ImVec2(safe_right - nav_w, tab_y));
		ImGui::SetNextItemWidth(nav_w);
		if (ImGui::BeginCombo("##project_view", views[std::clamp(pm_view, 0, 1)])) {
			for (int i = 0; i < 2; i++) {
				if (ImGui::Selectable(views[i], pm_view == i)) {
					pm_view = i;
				}
			}
			ImGui::EndCombo();
		}
		tabs_end = safe_right - nav_w;
	}

	if (window_buttons_w > 0.0f) {
		_draw_window_buttons(0.0f, ES(compact_vertical ? 34 : 40));
		const float drag_h_top = ES(10);
		const float drag_y_bottom = ES(compact_vertical ? 48 : 60);
		_add_caption_area(window_pos.x, window_pos.y, window_pos.x + window_w - window_buttons_w, window_pos.y + drag_h_top);
		_add_caption_area(window_pos.x, window_pos.y + drag_y_bottom, window_pos.x + window_w - window_buttons_w, window_pos.y + header_h);
		if (!compact_nav && tabs_end < window_w - window_buttons_w - ES(20)) {
			_add_caption_area(window_pos.x + tabs_end + ES(10), window_pos.y + ES(10), window_pos.x + window_w - window_buttons_w, window_pos.y + drag_h_top + ES(2));
		}
		_add_caption_area(window_pos.x + window_w - window_buttons_w, window_pos.y + ES(compact_vertical ? 34 : 40), window_pos.x + window_w, window_pos.y + header_h);
	}

	const float top_gap = ES(compact_vertical ? 12 : 22);
	const float title_y = header_h + top_gap;
	const char *page_title = pm_view == 0 ? "Vos projets" : "Projets de démonstration";
	const char *page_hint = pm_view == 0 ? "Reprenez une création ou démarrez un nouveau jeu." : "Découvrez les projets fournis avec MEX.";
	ImGui::SetCursorPos(ImVec2(outer, title_y));
	ImGui::PushFont(nullptr, style.FontSizeBase * (compact_vertical ? 1.28f : 1.45f));
	ImGui::TextUnformatted(page_title);
	const float title_line_h = ImGui::GetTextLineHeight();
	ImGui::PopFont();
	ImGui::SetCursorPos(ImVec2(outer, title_y + title_line_h + ES(2)));
	ImGui::PushFont(nullptr, style.FontSizeBase * 0.88f);
	ImGui::TextDisabled("%s", page_hint);
	const float hint_line_h = ImGui::GetTextLineHeight();
	ImGui::PopFont();

	const float action_y = title_y + title_line_h + hint_line_h + ES(compact_vertical ? 10 : 16);
	const float action_gap = std::max(style.ItemSpacing.x, ES(8));
	const float action_w = std::min(ES(174), std::max(ES(1), (content_w - action_gap * 2.0f) / 3.0f));
	const bool compact_actions = content_w < ES(480);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(10), ES(compact_vertical ? 6 : 8)));
	ImGui::SetCursorPos(ImVec2(outer, action_y));
	if (compact_actions) {
		if (_accent_button(ICON_PLUS "##new_project", action_w)) {
			pm_dialog = PM_DIALOG_CREATE;
			pm_dialog_open_request = true;
			pm_error.clear();
		}
		ImGui::SetItemTooltip("Créer un nouveau projet");
	} else if (_accent_button(ICON_PLUS "  Créer", action_w)) {
		pm_dialog = PM_DIALOG_CREATE;
		pm_dialog_open_request = true;
		pm_error.clear();
	}
	if (!compact_actions) {
		ImGui::SetItemTooltip("Créer un nouveau projet");
	}
	ImGui::SetCursorPos(ImVec2(outer + action_w + action_gap, action_y));
	if (compact_actions) {
		if (ImGui::Button(ICON_FOLDER_OPEN "##import_project", ImVec2(action_w, 0))) {
			pm_dialog = PM_DIALOG_IMPORT;
			pm_dialog_open_request = true;
			pm_error.clear();
		}
		ImGui::SetItemTooltip("Importer un projet existant");
	} else {
		if (ImGui::Button(ICON_FOLDER_OPEN "  Importer", ImVec2(action_w, 0))) {
			pm_dialog = PM_DIALOG_IMPORT;
			pm_dialog_open_request = true;
			pm_error.clear();
		}
		ImGui::SetItemTooltip("Ajouter un projet déjà présent sur cet ordinateur");
	}
	ImGui::SetCursorPos(ImVec2(outer + (action_w + action_gap) * 2.0f, action_y));
	if (compact_actions) {
		if (ImGui::Button(ICON_SCAN "##scan_projects", ImVec2(action_w, 0))) {
			_browse_dir("Dossier à parcourir à la recherche de projets", pm_new_parent, [this](const String &p_dir) {
				const int found = _pm_scan(p_dir, 103);
				_pm_save_list();
				pm_error = found > 0 ? String() : String("Aucun nouveau projet trouvé dans : ") + p_dir;
			});
		}
		ImGui::SetItemTooltip("Scanner un dossier et ses sous-dossiers");
	} else {
		if (ImGui::Button(ICON_SCAN "  Scanner", ImVec2(action_w, 0))) {
			_browse_dir("Dossier à parcourir à la recherche de projets", pm_new_parent, [this](const String &p_dir) {
				const int found = _pm_scan(p_dir, 103);
				_pm_save_list();
				pm_error = found > 0 ? String() : String("Aucun nouveau projet trouvé dans : ") + p_dir;
			});
		}
		ImGui::SetItemTooltip("Scanner un dossier et ses sous-dossiers à la recherche de projets");
	}
	const float action_h = ImGui::GetFrameHeight();
	ImGui::PopStyleVar();

	const float filter_y = action_y + action_h + ES(compact_vertical ? 8 : 12);
	const float filter_gap = std::max(style.ItemSpacing.x, ES(8));
	const float layout_group_w = ES(76);
	const float sort_w = std::min(ES(190), std::max(ES(112), content_w * 0.27f));
	const bool compact_filter = content_w < ES(560);
	float filter_rows_h = ImGui::GetFrameHeight();
	if (!compact_filter) {
		const float search_w = std::max(ES(96), content_w - sort_w - layout_group_w - filter_gap * 2.0f);
		ImGui::SetCursorPos(ImVec2(outer, filter_y));
		ImGui::SetNextItemWidth(search_w);
		ImGui::InputTextWithHint("##project_filter", ICON_SEARCH "  Rechercher un projet ou un dossier", &pm_filter);
		ImGui::SetCursorPos(ImVec2(outer + search_w + filter_gap, filter_y));
		ImGui::SetNextItemWidth(sort_w);
		const char *sorts[] = { "Dernière ouverture", "Nom", "Chemin" };
		if (ImGui::BeginCombo("##project_sort", sorts[std::clamp(pm_sort, 0, 2)])) {
			for (int i = 0; i < 3; i++) {
				if (ImGui::Selectable(sorts[i], pm_sort == i)) {
					pm_sort = i;
					_pm_save_list();
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip("Ordre de tri des projets");
		const float layout_x = outer + search_w + filter_gap + sort_w + filter_gap;
		const float toggle_w = std::max(ES(32), (layout_group_w - ES(4)) * 0.5f);
		for (int i = 0; i < 2; i++) {
			ImGui::SetCursorPos(ImVec2(layout_x + i * (toggle_w + ES(4)), filter_y));
			const bool active = pm_layout == i;
			ImGui::PushStyleColor(ImGuiCol_Button, col(active ? palette.accent : palette.frame, active ? 0.18f : 0.65f));
			ImGui::PushStyleColor(ImGuiCol_Text, col(active ? palette.accent : palette.text_dim));
			const char *icon = i == 0 ? ICON_MENU : ICON_GRID;
			if (ImGui::Button((String(icon) + (i == 0 ? "##list_layout" : "##grid_layout")).c_str(), ImVec2(toggle_w, 0))) {
				pm_layout = i;
				_pm_save_list();
			}
			ImGui::PopStyleColor(2);
			ImGui::SetItemTooltip(i == 0 ? "Afficher les projets en liste" : "Afficher les projets en grille");
		}
	} else {
		ImGui::SetCursorPos(ImVec2(outer, filter_y));
		ImGui::SetNextItemWidth(content_w);
		ImGui::InputTextWithHint("##project_filter", ICON_SEARCH "  Rechercher un projet ou un dossier", &pm_filter);
		const float controls_y = filter_y + ImGui::GetFrameHeight() + ES(8);
		filter_rows_h = ImGui::GetFrameHeight() * 2.0f + ES(8);
		const float toggle_w = ES(72);
		const float responsive_sort_w = std::max(ES(112), content_w - toggle_w - filter_gap);
		ImGui::SetCursorPos(ImVec2(outer, controls_y));
		ImGui::SetNextItemWidth(std::min(sort_w, responsive_sort_w));
		const char *sorts[] = { "Dernière ouverture", "Nom", "Chemin" };
		if (ImGui::BeginCombo("##project_sort", sorts[std::clamp(pm_sort, 0, 2)])) {
			for (int i = 0; i < 3; i++) {
				if (ImGui::Selectable(sorts[i], pm_sort == i)) {
					pm_sort = i;
					_pm_save_list();
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip("Ordre de tri des projets");
		const float layout_x = outer + content_w - toggle_w;
		const float toggle_button_w = (toggle_w - ES(4)) * 0.5f;
		for (int i = 0; i < 2; i++) {
			ImGui::SetCursorPos(ImVec2(layout_x + i * (toggle_button_w + ES(4)), controls_y));
			const bool active = pm_layout == i;
			ImGui::PushStyleColor(ImGuiCol_Button, col(active ? palette.accent : palette.frame, active ? 0.18f : 0.65f));
			ImGui::PushStyleColor(ImGuiCol_Text, col(active ? palette.accent : palette.text_dim));
			const char *icon = i == 0 ? ICON_MENU : ICON_GRID;
			if (ImGui::Button((String(icon) + (i == 0 ? "##list_layout_small" : "##grid_layout_small")).c_str(), ImVec2(toggle_button_w, 0))) {
				pm_layout = i;
				_pm_save_list();
			}
			ImGui::PopStyleColor(2);
			ImGui::SetItemTooltip(i == 0 ? "Afficher les projets en liste" : "Afficher les projets en grille");
		}
	}

	// Filtrage, favoris en tête, puis tri stable selon le choix du menu.
	const String filter = str_to_lower(str_strip(pm_filter));
	const bool is_demos = pm_view == 1;
	std::vector<int> order;
	int view_count = 0;
	for (int i = 0; i < (int)pm_projects.size(); i++) {
		const ProjectEntry &project = pm_projects[i];
		if (project.demo != is_demos) {
			continue;
		}
		view_count++;
		if (filter.empty() || str_to_lower(project.name).find(filter) != String::npos || str_to_lower(project.path).find(filter) != String::npos || str_to_lower(project.description).find(filter) != String::npos) {
			order.push_back(i);
		}
	}
	std::stable_sort(order.begin(), order.end(), [this](int a, int b) {
		const ProjectEntry &pa = pm_projects[a];
		const ProjectEntry &pb = pm_projects[b];
		if (pa.favorite != pb.favorite) {
			return pa.favorite;
		}
		if (pm_sort == 0 && pa.last_opened != pb.last_opened) {
			return pa.last_opened > pb.last_opened;
		}
		if (pm_sort == 2) {
			return str_to_lower(pa.path) < str_to_lower(pb.path);
		}
		return str_to_lower(pa.name) < str_to_lower(pb.name);
	});

	ProjectEntry *selected = nullptr;
	for (int index : order) {
		if (pm_projects[index].path == pm_selected) {
			selected = &pm_projects[index];
			break;
		}
	}
	if (!selected && !order.empty()) {
		pm_selected = pm_projects[order.front()].path;
		selected = &pm_projects[order.front()];
	} else if (order.empty()) {
		pm_selected.clear();
	}

	const float footer_h = ES(24);
	const float body_y = filter_y + filter_rows_h + ES(compact_vertical ? 10 : 16);
	const float footer_y = window_h - footer_h - ES(8);
	const float body_h = std::max(1.0f, footer_y - body_y - ES(10));
	const float panel_gap = ES(14);
	const bool show_details = content_w >= ES(900);
	const float detail_w = show_details ? std::min(ES(340), content_w * 0.34f) : 0.0f;
	const float project_w = show_details ? std::max(ES(300), content_w - detail_w - panel_gap) : content_w;
	ImGui::SetCursorPos(ImVec2(outer, body_y));

	ImGui::PushStyleColor(ImGuiCol_ChildBg, col(palette.bg_dark));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ES(12), ES(12)));
	ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, ES(8));
	ImGui::BeginChild("##project_library", ImVec2(project_w, body_h), ImGuiChildFlags_Borders);
	const ImVec2 list_origin = ImGui::GetCursorScreenPos();
	const ImVec2 list_avail = ImGui::GetContentRegionAvail();
	if (order.empty()) {
		const float block_h = ES(128);
		const float y = std::max(ImGui::GetCursorPosY(), ImGui::GetCursorPosY() + (list_avail.y - block_h) * 0.35f);
		const char *empty_title = filter.empty() ? (is_demos ? "Aucun projet de démonstration" : "Aucun projet pour l'instant") : "Aucun résultat";
		const char *empty_hint = filter.empty() ? (is_demos ? "Les exemples seront listés ici dès qu'ils sont installés." : "Créez un projet ou importez un dossier contenant project.mex.") : "Essayez un autre nom ou videz le filtre.";
		ImGui::SetCursorPos(ImVec2(ImGui::GetStyle().WindowPadding.x, y));
		ImGui::PushFont(nullptr, style.FontSizeBase * 1.28f);
		ImGui::TextWrapped("%s", empty_title);
		ImGui::PopFont();
		ImGui::Dummy(ImVec2(0, ES(4)));
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextDisabled("%s", empty_hint);
		ImGui::PopTextWrapPos();
		if (!filter.empty()) {
			ImGui::Dummy(ImVec2(0, ES(8)));
			if (ImGui::Button(ICON_CLOSE "  Effacer le filtre")) {
				pm_filter.clear();
			}
		}
	} else if (pm_layout == 1) {
		const float card_gap = ES(10);
		const float minimum_card_w = ES(220);
		int columns = (int)((list_avail.x + card_gap) / (minimum_card_w + card_gap));
		columns = std::clamp(columns, 1, 4);
		const float card_w = std::max(1.0f, (list_avail.x - card_gap * (columns - 1)) / columns);
		const float card_h = ES(160);
		for (size_t i = 0; i < order.size(); i++) {
			const int col_index = (int)(i % (size_t)columns);
			const int row_index = (int)(i / (size_t)columns);
			ImGui::SetCursorScreenPos(ImVec2(list_origin.x + col_index * (card_w + card_gap), list_origin.y + row_index * (card_h + card_gap)));
			_draw_project_folder(pm_projects[order[i]], ImVec2(card_w, card_h), true);
		}
	} else {
		const float row_gap = ES(8);
		const float row_h = ES(96);
		for (size_t i = 0; i < order.size(); i++) {
			ImGui::SetCursorScreenPos(ImVec2(list_origin.x, list_origin.y + i * (row_h + row_gap)));
			_draw_project_folder(pm_projects[order[i]], ImVec2(list_avail.x, row_h), false);
		}
	}
	ImGui::EndChild();
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor();

	if (show_details) {
		ImGui::SetCursorPos(ImVec2(outer + project_w + panel_gap, body_y));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, col(palette.bg_dark));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ES(16), ES(14)));
		ImGui::BeginChild("##project_details", ImVec2(detail_w, body_h), ImGuiChildFlags_Borders);
		const float details_action_w = ImGui::GetContentRegionAvail().x;
		if (selected) {
			ImGui::TextDisabled(selected->demo ? "PROJET DÉMO" : "PROJET SÉLECTIONNÉ");
			ImGui::Dummy(ImVec2(0, ES(3)));
			ImGui::PushFont(nullptr, style.FontSizeBase * 1.28f);
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextWrapped("%s", selected->name.c_str());
			ImGui::PopTextWrapPos();
			ImGui::PopFont();
			if (selected->favorite) {
				ImGui::TextColored(col(palette.warning), ICON_STAR "  Favori");
			}
			if (selected->missing) {
				ImGui::TextColored(col(palette.warning), ICON_WARNING "  Projet introuvable");
			}
			ImGui::SeparatorText("Emplacement");
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextWrapped("%s", selected->path.c_str());
			ImGui::PopTextWrapPos();
			if (!selected->description.empty()) {
				ImGui::SeparatorText("Description");
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextWrapped("%s", selected->description.c_str());
				ImGui::PopTextWrapPos();
			}
			if (!selected->main_scene.empty()) {
				ImGui::SeparatorText("Scène principale");
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextWrapped("%s", selected->main_scene.c_str());
				ImGui::PopTextWrapPos();
			}
			if (!selected->missing && selected->width > 0 && selected->height > 0) {
				ImGui::SeparatorText("Résolution");
				ImGui::Text("%d × %d", selected->width, selected->height);
			}
			ImGui::SeparatorText("Activité");
			ImGui::TextDisabled("Dernière ouverture : %s", _relative_date(selected->last_opened).c_str());
			ImGui::Dummy(ImVec2(0, ES(8)));
			ImGui::BeginDisabled(selected->missing);
			if (_accent_button(ICON_EDIT "  Ouvrir dans l'éditeur", details_action_w)) {
				_pm_open_project(selected->path);
			}
			const bool can_run = !selected->missing && !selected->main_scene.empty();
			ImGui::BeginDisabled(!can_run);
			if (ImGui::Button(ICON_PLAY "  Lancer le jeu", ImVec2(details_action_w, 0))) {
				_pm_open_project(selected->path, true);
			}
			ImGui::EndDisabled();
			if (!can_run) {
				ImGui::SetItemTooltip(selected->missing ? "Le dossier du projet est introuvable." : "Aucune scène principale n'est définie dans project.mex.");
			}
			ImGui::EndDisabled();
			ImGui::Dummy(ImVec2(0, ES(4)));
			const float small_gap = style.ItemSpacing.x;
			const float small_w = std::max(ES(40), (details_action_w - small_gap) * 0.5f);
			if (ImGui::Button(ICON_RENAME "  Renommer", ImVec2(small_w, 0))) {
				pm_new_name = selected->name;
				pm_dialog = PM_DIALOG_RENAME;
				pm_dialog_open_request = true;
				pm_error.clear();
			}
			ImGui::SameLine(0, small_gap);
			ImGui::BeginDisabled(selected->missing);
			if (ImGui::Button(ICON_FOLDER_OPEN "  Dossier", ImVec2(small_w, 0))) {
				const String uri = _file_uri(selected->path);
				if (SDL_OpenURL(uri.c_str()) != 0) {
					pm_error = "Impossible d'ouvrir le dossier : " + selected->path;
				}
			}
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("Afficher le dossier du projet dans le gestionnaire de fichiers");
			ImGui::Dummy(ImVec2(0, ES(8)));
			ImGui::PushStyleColor(ImGuiCol_Text, col(palette.error));
			if (ImGui::Button(ICON_TRASH "  Retirer de la liste", ImVec2(details_action_w, 0))) {
				_pm_remove_project(selected->path);
			}
			ImGui::PopStyleColor();
			ImGui::SetItemTooltip("Retire le projet de MEX sans supprimer ses fichiers.");
		} else {
			ImGui::TextDisabled("Sélectionnez un projet pour afficher ses détails.");
		}
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}

	// Pied de page : compteur ou message d'état, tronqué proprement si le chemin est long.
	ImGui::SetCursorPos(ImVec2(outer, footer_y));
	ImGui::PushFont(nullptr, style.FontSizeBase * 0.82f);
	const ImVec2 footer_pos = ImGui::GetCursorScreenPos();
	const String footer = pm_error.empty()
			? (filter.empty() ? vformat("%d projet%s  ·  MEX %s", view_count, view_count == 1 ? "" : "s", MEX_VERSION) : vformat("%d sur %d projet%s  ·  MEX %s", (int)order.size(), view_count, view_count == 1 ? "" : "s", MEX_VERSION))
			: pm_error;
	_text_ellipsis(bg, footer_pos, u32(pm_error.empty() ? palette.text_dim : palette.error), footer, content_w);
	ImGui::Dummy(ImVec2(content_w, ImGui::GetTextLineHeight()));
	ImGui::PopFont();

	ImGui::End();
	_draw_project_dialogs();
	_draw_dir_browser();
}

void EditorNode::_draw_project_dialogs() {
	if (pm_dialog_open_request) {
		pm_dialog_open_request = false;
		ImGui::OpenPopup("###PmDialog");
	}
	if (pm_dialog == PM_DIALOG_NONE) {
		return;
	}

	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	const ImGuiStyle &style = ImGui::GetStyle();
	const int dialog = std::clamp(pm_dialog, (int)PM_DIALOG_CREATE, (int)PM_DIALOG_RENAME);
	const char *titles[] = { "", ICON_PLUS "  Créer un projet###PmDialog", ICON_FOLDER_OPEN "  Importer un projet###PmDialog", ICON_RENAME "  Renommer le projet###PmDialog" };
	ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	const ImVec2 dialog_size = EditorUI::dialog_size(620, 480);
	ImGui::SetNextWindowSize(ImVec2(dialog_size.x, 0.0f), ImGuiCond_Appearing);
	bool open = true;
	if (!ImGui::BeginPopupModal(titles[dialog], &open, ImGuiWindowFlags_NoSavedSettings)) {
		if (!ImGui::IsPopupOpen("###PmDialog")) {
			pm_dialog = PM_DIALOG_NONE;
		}
		return;
	}

	const float content_w = ImGui::GetContentRegionAvail().x;
	const bool inline_fields = content_w >= ES(420);
	const float label_w = std::min(ES(132), content_w * 0.31f);
	const float spacing = style.ItemSpacing.x;
	bool confirm = false;
	bool close = !open;
	const char *confirm_label = "Valider";

	auto field_label = [&](const char *p_label) {
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled("%s", p_label);
		if (inline_fields) {
			ImGui::SameLine(label_w);
		}
	};
	auto draw_path_input = [&](const char *p_label, const char *p_id, std::string *p_value, const char *p_browse_title, const String &p_start, std::function<void(const String &)> p_callback, bool p_focus) {
		field_label(p_label);
		const float row_w = ImGui::GetContentRegionAvail().x;
		const bool inline_browse = inline_fields && row_w >= ES(300);
		const float browse_w = inline_browse ? std::min(ES(128), row_w * 0.30f) : std::min(ES(128), row_w);
		if (inline_browse) {
			ImGui::SetNextItemWidth(std::max(ES(80), row_w - browse_w - spacing));
		} else {
			ImGui::SetNextItemWidth(row_w);
		}
		if (p_focus && ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		const ImGuiInputTextFlags flags = p_focus ? ImGuiInputTextFlags_EnterReturnsTrue : ImGuiInputTextFlags_None;
		if (ImGui::InputText(p_id, p_value, flags)) {
			confirm = true;
		}
		if (inline_browse) {
			ImGui::SameLine(0.0f, spacing);
		}
		if (!inline_browse && row_w >= ES(180)) {
			ImGui::Dummy(ImVec2(0, ES(2)));
		}
		const bool icon_only = row_w < ES(210);
		const char *browse_label = icon_only ? ICON_FOLDER_OPEN "##browse" : ICON_FOLDER_OPEN "  Parcourir";
		if (ImGui::Button(browse_label, ImVec2(std::min(browse_w, ImGui::GetContentRegionAvail().x), 0))) {
			_browse_dir(p_browse_title, p_start, std::move(p_callback));
		}
		ImGui::SetItemTooltip("Parcourir les dossiers");
	};

	if (dialog == PM_DIALOG_CREATE) {
		confirm_label = "Créer et ouvrir";
		field_label("Nom du projet");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		confirm |= ImGui::InputText("##name", &pm_new_name, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		draw_path_input("Emplacement", "##parent", &pm_new_parent, "Dossier où créer le projet", pm_new_parent, [this](const String &p_dir) { pm_new_parent = p_dir; }, false);
		const String name = str_strip(pm_new_name);
		ImGui::TextDisabled("Le projet sera créé dans :");
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextWrapped("%s", name.empty() ? "…" : path_join(pm_new_parent, name).c_str());
		ImGui::PopTextWrapPos();

		ImGui::Dummy(ImVec2(0, ES(5)));
		ImGui::TextUnformatted("Modèle de départ");
		struct Template {
			const char *icon;
			const char *title;
			const char *text;
		};
		const Template templates[3] = {
			{ ICON_FILE, "Projet vide", "Aucune scène : une page blanche pour commencer." },
			{ ICON_VIEW_2D, "Jeu 2D", "Une scène 2D, une caméra et un titre." },
			{ ICON_VIEW_3D, "Jeu 3D", "Un sol, un cube, une caméra et un soleil." },
		};
		const float template_w = ImGui::GetContentRegionAvail().x;
		if (template_w >= ES(520)) {
			const float card_gap = spacing;
			const float card_w = (template_w - card_gap * 2.0f) / 3.0f;
			const float card_h = ES(118);
			for (int i = 0; i < 3; i++) {
				if (i > 0) {
					ImGui::SameLine(0.0f, card_gap);
				}
				ImGui::PushID(i);
				const ImVec2 pos = ImGui::GetCursorScreenPos();
				ImGui::SetNextItemAllowOverlap();
				if (ImGui::InvisibleButton("##template", ImVec2(card_w, card_h))) {
					pm_template = i;
				}
				const bool hovered = ImGui::IsItemHovered();
				const bool current = pm_template == i;
				const ImVec2 end(pos.x + card_w, pos.y + card_h);
				ImDrawList *dl = ImGui::GetWindowDrawList();
				dl->AddRectFilled(pos, end, u32(current ? palette.accent : (hovered ? palette.bg_light : palette.frame), current ? 0.16f : 1.0f), ES(8));
				dl->AddRect(pos, end, u32(current ? palette.accent : palette.border, current ? 1.0f : 0.75f), ES(8), 0, current ? std::max(1.0f, ES(1.5f)) : 1.0f);
				dl->PushClipRect(pos, end, true);
				ImGui::PushFont(nullptr, style.FontSizeBase * 1.55f);
				dl->AddText(ImVec2(pos.x + ES(12), pos.y + ES(10)), u32(current ? palette.accent : palette.text_dim), templates[i].icon);
				ImGui::PopFont();
				dl->AddText(ImVec2(pos.x + ES(12), pos.y + ES(44)), u32(palette.text), templates[i].title);
				ImGui::PushFont(nullptr, style.FontSizeBase * 0.80f);
				dl->AddText(nullptr, 0.0f, ImVec2(pos.x + ES(12), pos.y + ES(66)), u32(palette.text_dim), templates[i].text, nullptr, card_w - ES(24));
				ImGui::PopFont();
				dl->PopClipRect();
				ImGui::PopID();
			}
		} else {
			for (int i = 0; i < 3; i++) {
				ImGui::PushID(i);
				const String label = String(templates[i].icon) + "  " + templates[i].title;
				if (ImGui::Selectable(label.c_str(), pm_template == i, ImGuiSelectableFlags_None, ImVec2(0, ES(32)))) {
					pm_template = i;
				}
				ImGui::PopID();
			}
			ImGui::TextDisabled("%s", templates[pm_template].text);
		}
	} else if (dialog == PM_DIALOG_IMPORT) {
		confirm_label = "Importer et ouvrir";
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextWrapped("Indiquez le dossier du projet, celui qui contient %s.", ProjectSettings::PROJECT_FILE);
		ImGui::PopTextWrapPos();
		ImGui::Dummy(ImVec2(0, ES(4)));
		draw_path_input("Dossier du projet", "##open_path", &pm_open_path, "Dossier du projet à importer", pm_open_path.empty() ? pm_new_parent : pm_open_path, [this](const String &p_dir) { pm_open_path = p_dir; }, true);
	} else if (dialog == PM_DIALOG_RENAME) {
		confirm_label = "Renommer";
		field_label("Nouveau nom");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		confirm |= ImGui::InputText("##rename", &pm_new_name, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		ImGui::TextDisabled("Seul le nom affiché change ; le dossier du projet reste inchangé.");
	}

	if (!pm_error.empty()) {
		ImGui::Dummy(ImVec2(0, ES(4)));
		ImGui::PushStyleColor(ImGuiCol_Text, col(palette.error));
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextWrapped(ICON_WARNING "  %s", pm_error.c_str());
		ImGui::PopTextWrapPos();
		ImGui::PopStyleColor();
	}
	ImGui::Dummy(ImVec2(0, ES(8)));

	const float action_avail = ImGui::GetContentRegionAvail().x;
	const float action_gap = style.ItemSpacing.x;
	const float cancel_w = std::min(ES(120), std::max(1.0f, (action_avail - action_gap) * 0.40f));
	float confirm_w = std::min(std::max(ES(120), ImGui::CalcTextSize(confirm_label).x + style.FramePadding.x * 2.0f + ES(8)), std::max(1.0f, action_avail - cancel_w - action_gap));
	if (confirm_w < ImGui::CalcTextSize(confirm_label).x + style.FramePadding.x * 2.0f) {
		confirm_label = "Valider";
		confirm_w = std::min(std::max(ES(96), ImGui::CalcTextSize(confirm_label).x + style.FramePadding.x * 2.0f), std::max(1.0f, action_avail - cancel_w - action_gap));
	}
	const float action_total = cancel_w + action_gap + confirm_w;
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, action_avail - action_total));
	if (ImGui::Button("Annuler", ImVec2(cancel_w, 0))) {
		close = true;
	}
	ImGui::SameLine(0.0f, action_gap);
	confirm |= _accent_button(confirm_label, confirm_w);

	if (confirm) {
		if (dialog == PM_DIALOG_CREATE) {
			const String name = str_strip(pm_new_name);
			if (name.empty()) {
				pm_error = "Le nom du projet est vide.";
			} else if (name.find_first_of("/\\:*?\"<>|") != String::npos) {
				pm_error = "Le nom ne peut pas contenir les caractères / \\ : * ? \" < > |";
			} else {
				const String dir = _absolute(path_join(pm_new_parent, name));
				const int kind = pm_template;
				pm_error.clear();
				if (_create_project(dir, name, kind)) {
					close = true;
					_defer([this, dir]() { _open_project(dir); });
				}
			}
		} else if (dialog == PM_DIALOG_IMPORT) {
			String dir = str_strip(pm_open_path);
			if (path_get_file(dir) == ProjectSettings::PROJECT_FILE) {
				dir = path_get_base_dir(dir);
			}
			if (dir.empty()) {
				pm_error = "Indiquez le dossier du projet.";
			} else if (!_is_project_dir(dir)) {
				pm_error = "Aucun fichier " + String(ProjectSettings::PROJECT_FILE) + " dans : " + dir;
			} else {
				pm_error.clear();
				close = true;
				dir = _absolute(dir);
				_defer([this, dir]() { _open_project(dir); });
			}
		} else if (dialog == PM_DIALOG_RENAME) {
			const String name = str_strip(pm_new_name);
			ProjectEntry *project = _pm_find(pm_selected);
			if (name.empty()) {
				pm_error = "Le nom du projet est vide.";
			} else if (project) {
				const String file = path_join(project->path, ProjectSettings::PROJECT_FILE);
				ConfigFile config;
				if (config.load(file) == OK) {
					config.set_value("application", "name", Variant(name));
					if (config.save(file) == OK) {
						_pm_refresh(*project);
						pm_error.clear();
						close = true;
					} else {
						pm_error = "Impossible d'écrire : " + file;
					}
				} else {
					pm_error = "Impossible de lire : " + file;
				}
			}
		}
	}
	if (close) {
		pm_dialog = PM_DIALOG_NONE;
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}

// ---------------------------------------------------------------------------
// Ouverture et fermeture d'un projet
// ---------------------------------------------------------------------------
bool EditorNode::_open_project(const String &p_path) {
	if (p_path.empty() || !_is_project_dir(p_path)) {
		pm_error = "Aucun fichier " + String(ProjectSettings::PROJECT_FILE) + " dans : " + p_path;
		return false;
	}
	if (ProjectSettings::get_singleton()->setup(p_path) != OK) {
		pm_error = "Impossible de charger le projet : " + p_path;
		return false;
	}
	pm_error.clear();
	project_loaded = true;
	_project_opened();
	return true;
}
