// Gestionnaire de projets : la page d'accueil de l'éditeur.
//
// Refonte #4 — dossiers de projets avec le nom du jeu, disposition choisie par
// l'utilisateur (liste ou grille). Interface fluide, tous les boutons fonctionnels,
// couleurs issues du THÈME (EditorNode::palette) — aucune couleur propre à la page.
// « MEX » est placé en dessous du logo. Pas de conteneurs carrés, pas d'icônes de
// projet : chaque projet est un dossier portant le nom du jeu.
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
	const char *begin = p_text.c_str();
	const char *end = begin + p_text.size();
	if (ImGui::CalcTextSize(begin, end).x <= p_max_width) {
		p_dl->AddText(p_pos, p_color, begin, end);
		return;
	}
	const float dots = ImGui::CalcTextSize("...").x;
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
		_pm_add(p_dir, p_depth >= 100, p_demo);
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
	ImGui::SetNextWindowSize(ImVec2(std::min(ES(640), viewport->WorkSize.x - ES(40)), std::min(ES(520), viewport->WorkSize.y - ES(40))), ImGuiCond_Appearing);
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

	const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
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
		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(col(palette.accent), ICON_ROCKET "  Ce dossier contient un projet MEX");
		ImGui::SameLine();
	}
	const float button_w = ES(150);
	ImGui::SetCursorPosX(ImGui::GetWindowWidth() - button_w * 2 - ImGui::GetStyle().ItemSpacing.x - ImGui::GetStyle().WindowPadding.x);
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
// Dossier de projet — nom du jeu, pas d'icône, pas de conteneur carré.
// Couleurs du THÈME (palette). Disposition adaptée à la liste ou la grille.
// ---------------------------------------------------------------------------
void EditorNode::_draw_project_folder(ProjectEntry &p_project, const ImVec2 &p_size, bool p_grid) {
	const ImGuiStyle &style = ImGui::GetStyle();
	ImGui::PushID(p_project.path.c_str());
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	const ImVec2 end(pos.x + p_size.x, pos.y + p_size.y);
	ImDrawList *dl = ImGui::GetWindowDrawList();

	ImGui::SetNextItemAllowOverlap();
	if (ImGui::InvisibleButton("##folder", p_size)) {
		pm_selected = p_project.path;
	}
	const bool hovered = ImGui::IsItemHovered();
	const bool selected = pm_selected == p_project.path;

	// Fond sobre selon l'état : sélection, survol, ou rien (pas de conteneur carré).
	if (selected) {
		dl->AddRectFilled(pos, end, u32(palette.accent, palette.dark ? 0.12f : 0.10f), style.FrameRounding);
	} else if (hovered) {
		dl->AddRectFilled(pos, end, u32(palette.bg_light, 0.7f), style.FrameRounding);
	}

	if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !p_project.missing) {
		const String target = p_project.path;
		_defer([this, target]() { _open_project(target); });
	}
	if (ImGui::BeginPopupContextItem("##ctx")) {
		pm_selected = p_project.path;
		const String target = p_project.path;
		if (ImGui::MenuItem(ICON_EDIT "  Modifier", nullptr, false, !p_project.missing)) {
			_defer([this, target]() { _open_project(target); });
		}
		if (ImGui::MenuItem(ICON_PLAY "  Exécuter", nullptr, false, !p_project.missing && !p_project.main_scene.empty())) {
			_defer([this, target]() {
				pm_play_after_open = true;
				if (!_open_project(target)) {
					pm_play_after_open = false;
				}
			});
		}
		if (ImGui::MenuItem(ICON_COPY "  Copier le chemin")) {
			ImGui::SetClipboardText(p_project.path.c_str());
		}
		ImGui::EndPopup();
	}

	// --- Icône de dossier (toujours un dossier, pas l'icône du projet) ---
	const float pad = ES(10);
	const float icon_size = p_grid ? ES(40) : ES(32);
	const ImVec2 icon_pos(pos.x + pad, pos.y + pad);
	ImGui::PushFont(nullptr, icon_size);
	const ImVec2 icon_ts = ImGui::CalcTextSize(ICON_FOLDER);
	dl->AddText(ImVec2(icon_pos.x + (icon_size - icon_ts.x) * 0.5f, icon_pos.y + (icon_size - icon_ts.y) * 0.5f),
		u32(p_project.missing ? palette.warning : palette.folder), ICON_FOLDER);
	ImGui::PopFont();

	// --- Favori (étoile), coin haut droit ---
	{
		const ImVec2 star_pos(end.x - pad - ImGui::GetFrameHeight(), pos.y + pad);
		ImGui::SetCursorScreenPos(star_pos);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, col(p_project.favorite ? palette.warning : palette.text_dim, p_project.favorite ? 1.0f : 0.6f));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(4), ES(2)));
		if (ImGui::Button(ICON_STAR "##fav", ImVec2(ImGui::GetFrameHeight(), 0))) {
			p_project.favorite = !p_project.favorite;
			_pm_save_list();
		}
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		ImGui::SetItemTooltip(p_project.favorite ? "Retirer des favoris" : "Ajouter aux favoris (affiché en tête de liste)");
	}

	// --- Nom du jeu (juste le nom, pas d'icône de projet) ---
	const float text_x = icon_pos.x + icon_size + ES(12);
	const float text_w = end.x - pad - text_x;
	const float title_size = ImGui::GetStyle().FontSizeBase * (p_grid ? 1.08f : 1.18f);
	ImGui::PushFont(nullptr, title_size);
	const float title_h = ImGui::GetTextLineHeight();
	const float text_y = icon_pos.y + (icon_size - title_h) * 0.5f;
	_text_ellipsis(dl, ImVec2(text_x, text_y), u32(p_project.missing ? palette.text_dim : palette.text), p_project.name, text_w);
	ImGui::PopFont();

	// --- Sous-texte : chemin ou « introuvable » ---
	if (!p_grid) {
		const String subtitle = p_project.missing ? "Introuvable : " + p_project.path : p_project.path;
		ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
		_text_ellipsis(dl, ImVec2(text_x, text_y + title_h + ES(3)),
			u32(p_project.missing ? palette.warning : palette.text_dim), subtitle, text_w);
		ImGui::PopFont();
	}

	// --- Pied : date + définition (liste seulement) ---
	if (!p_grid) {
		const float footer_y = end.y - pad - ImGui::GetTextLineHeight();
		const String date = _relative_date(p_project.last_opened);
		const String resolution = p_project.missing ? String() : vformat("%d × %d", p_project.width, p_project.height);
		dl->AddText(ImVec2(pos.x + pad, footer_y), u32(palette.text_dim), date.c_str());
		if (!resolution.empty()) {
			const ImVec2 res_ts = ImGui::CalcTextSize(resolution.c_str());
			dl->AddText(ImVec2(end.x - pad - res_ts.x, footer_y), u32(palette.text_dim), resolution.c_str());
		}
	}

	// --- Boutons d'action au survol (fonctionnels) ---
	if (hovered && !p_project.missing) {
		const float act_h = ImGui::GetFrameHeight();
		const float act_w = ES(28);
		const ImVec2 base(end.x - pad - act_w, end.y - pad - act_h);
		ImGui::SetCursorScreenPos(base);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, u32(palette.success));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(4), ES(2)));
		if (ImGui::Button(ICON_PLAY "##run", ImVec2(act_w, 0))) {
			const String target = p_project.path;
			_defer([this, target]() {
				pm_play_after_open = true;
				if (!_open_project(target)) {
					pm_play_after_open = false;
				}
			});
		}
		ImGui::SetItemTooltip("Exécuter");
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		ImGui::SetCursorScreenPos(ImVec2(base.x - act_w - ImGui::GetStyle().ItemSpacing.x, base.y));
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, u32(palette.accent));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(4), ES(2)));
		if (ImGui::Button(ICON_EDIT "##edit", ImVec2(act_w, 0))) {
			const String target = p_project.path;
			_defer([this, target]() { _open_project(target); });
		}
		ImGui::SetItemTooltip("Modifier");
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
	}

	if (hovered) {
		ImGui::SetItemTooltip("%s", p_project.path.c_str());
	}

	ImGui::SetCursorScreenPos(ImVec2(pos.x, end.y + ES(6)));
	ImGui::Dummy(ImVec2(0, 0));
	ImGui::PopID();
}

// ---------------------------------------------------------------------------
// Interface — page d'accueil
// ---------------------------------------------------------------------------
void EditorNode::_draw_project_manager() {
	if (!pm_scanned) {
		pm_scanned = true;
		_pm_load_list();
		DisplayServer::get_singleton()->window_set_title("MEX - Gestionnaire de projets");
	}
	const ImGuiStyle &style = ImGui::GetStyle();
	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImDrawList *bg = ImGui::GetBackgroundDrawList();

	// --- Bandeau supérieur : fond du thème, logo + « MEX » en dessous ---
	const float header_h = ES(76);
	bg->AddRectFilled(viewport->Pos, ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + header_h), u32(palette.bg_dark));
	bg->AddRectFilled(ImVec2(viewport->Pos.x, viewport->Pos.y + header_h), ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y), u32(palette.bg));
	bg->AddLine(ImVec2(viewport->Pos.x, viewport->Pos.y + header_h), ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + header_h), u32(palette.border));

	// Logo + « MEX » en dessous, à gauche.
	const float logo_size = ES(42);
	const ImVec2 logo_pos(viewport->Pos.x + ES(22), viewport->Pos.y + ES(16));
	_pm_draw_brand_header(bg, logo_pos, logo_size, header_h);

	ImGui::SetNextWindowPos(viewport->Pos);
	ImGui::SetNextWindowSize(viewport->Size);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ES(22), ES(12)));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::Begin("###ProjectManager", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);
	ImGui::PopStyleVar(3);

	const float window_w = ImGui::GetWindowWidth();
	const ImVec2 window_pos = ImGui::GetWindowPos();

	// --- Titre et onglets (pas de « > » devant « mes projets ») ---
	{
		const float title_x = logo_pos.x + logo_size + ES(18);
		const float window_buttons_w = _get_window_buttons_width();
		const float right_limit = window_buttons_w > 0.0f ? window_w - window_buttons_w - ES(14) : window_w - ES(22);
		const float title_avail = right_limit - title_x - ES(20);

		// Onglets : Mes projets / Projets démo (sans « > »).
		const char *views[] = { "Mes projets", "Projets démo" };
		const float tab_w = ES(130);
		(void)title_avail;
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(12), ES(8)));
		for (int i = 0; i < 2; i++) {
			const bool active = pm_view == i;
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_Text, col(active ? palette.accent : palette.text_dim));
			if (ImGui::Button(views[i], ImVec2(tab_w, 0))) {
				pm_view = i;
			}
			ImGui::PopStyleColor(2);
			if (i == 0) {
				ImGui::SameLine(0.0f, ES(6));
			}
		}
		ImGui::PopStyleVar();

		if (window_buttons_w > 0.0f) {
			_draw_window_buttons(0.0f, ES(32));
			const float x0 = window_pos.x, y0 = window_pos.y;
			const float buttons_end = title_x + tab_w * 2 + ES(12);
			_add_caption_area(x0, y0, x0 + title_x, y0 + header_h);
			_add_caption_area(x0 + title_x, y0, x0 + buttons_end, y0 + header_h);
			_add_caption_area(x0 + buttons_end, y0, x0 + window_w - window_buttons_w, y0 + header_h);
			_add_caption_area(x0 + window_w - window_buttons_w, y0 + ES(32), x0 + window_w, y0 + header_h);
		}
	}

	// --- Barre d'outils : actions à gauche, recherche / tri / disposition à droite ---
	ImGui::SetCursorPos(ImVec2(ES(22), header_h + ES(16)));
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(14), ES(8)));
	if (_accent_button(ICON_PLUS "  Créer")) {
		pm_dialog = PM_DIALOG_CREATE;
		pm_dialog_open_request = true;
		pm_error.clear();
	}
	ImGui::SetItemTooltip("Créer un nouveau projet");
	ImGui::SameLine();
	if (ImGui::Button(ICON_FOLDER_OPEN "  Importer")) {
		pm_dialog = PM_DIALOG_IMPORT;
		pm_dialog_open_request = true;
		pm_error.clear();
	}
	ImGui::SetItemTooltip("Ajouter à la liste un projet présent sur ce poste");
	ImGui::SameLine();
	if (ImGui::Button(ICON_SCAN "  Scanner")) {
		_browse_dir("Dossier à parcourir à la recherche de projets", pm_new_parent, [this](const String &p_dir) {
			const int found = _pm_scan(p_dir, 103);
			_pm_save_list();
			pm_error = found > 0 ? String() : "Aucun nouveau projet trouvé dans : " + p_dir;
		});
	}
	ImGui::SetItemTooltip("Chercher tous les projets d'un dossier et de ses sous-dossiers");

	// Recherche, tri et disposition s'adaptent à la largeur.
	const char *sorts[] = { "Dernière ouverture", "Nom", "Chemin" };
	const float sort_w = std::min(ES(190), std::max(window_w - ES(44), ES(60)) * 0.42f);
	float sort_label_w = ImGui::CalcTextSize("Trier par").x + style.ItemSpacing.x;
	float search_x = ImGui::GetItemRectMax().x - window_pos.x + ES(24);
	const float sort_x = window_w - ES(22) - sort_w;
	bool toolbar_two_rows = false;
	if (sort_x - sort_label_w - ES(16) - search_x < ES(150)) {
		sort_label_w = 0.0f;
	}
	if (sort_x - sort_label_w - ES(16) - search_x < ES(120)) {
		toolbar_two_rows = true;
		search_x = ES(22);
	}
	const float toolbar_row_h = ImGui::GetFrameHeight() + ES(8);
	if (toolbar_two_rows) {
		ImGui::SetCursorPos(ImVec2(search_x, header_h + ES(16) + toolbar_row_h));
	} else {
		ImGui::SameLine(search_x);
	}
	const float toolbar_y = ImGui::GetCursorPosY();

	// Bouton de disposition : liste / grille — choix de l'utilisateur.
	{
		const float layout_w = ImGui::GetFrameHeight() + ES(10);
		ImGui::SetCursorPos(ImVec2(search_x, toolbar_y));
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, col(palette.text_dim));
		if (ImGui::Button(pm_layout == 0 ? ICON_MENU "###layout" : ICON_GRID "###layout", ImVec2(layout_w, 0))) {
			pm_layout = 1 - pm_layout;
			_pm_save_list();
		}
		ImGui::PopStyleColor(2);
		ImGui::SetItemTooltip(pm_layout == 0 ? "Disposition : liste (cliquer pour la grille)" : "Disposition : grille (cliquer pour la liste)");
		ImGui::SameLine();
	}

	ImGui::SetNextItemWidth(std::max(ES(60), sort_x - sort_label_w - ES(16) - search_x - ES(44)));
	ImGui::InputTextWithHint("##filter", ICON_SEARCH "  Filtrer les projets", &pm_filter);
	if (sort_label_w > 0.0f) {
		ImGui::SetCursorPos(ImVec2(sort_x - sort_label_w, toolbar_y));
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled("Trier par");
	}
	ImGui::SetCursorPos(ImVec2(sort_x, toolbar_y));
	ImGui::SetNextItemWidth(sort_w);
	if (ImGui::BeginCombo("##sort", sorts[std::clamp(pm_sort, 0, 2)])) {
		for (int i = 0; i < 3; i++) {
			if (ImGui::Selectable(sorts[i], pm_sort == i)) {
				pm_sort = i;
				_pm_save_list();
			}
		}
		ImGui::EndCombo();
	}
	if (sort_label_w <= 0.0f) {
		ImGui::SetItemTooltip("Trier par");
	}
	ImGui::PopStyleVar();

	// --- Liste filtrée et triée ---
	const String filter = str_to_lower(str_strip(pm_filter));
	std::vector<int> order;
	const bool is_demos = pm_view == 1;
	for (int i = 0; i < (int)pm_projects.size(); i++) {
		const ProjectEntry &project = pm_projects[i];
		if (project.demo != is_demos) {
			continue;
		}
		if (filter.empty() || str_to_lower(project.name).find(filter) != String::npos || str_to_lower(project.path).find(filter) != String::npos) {
			order.push_back(i);
		}
	}
	std::stable_sort(order.begin(), order.end(), [this](int a, int b) {
		const ProjectEntry &pa = pm_projects[a], &pb = pm_projects[b];
		if (pa.favorite != pb.favorite) {
			return pa.favorite; // les favoris d'abord
		}
		if (pm_sort == 0 && pa.last_opened != pb.last_opened) {
			return pa.last_opened > pb.last_opened;
		}
		if (pm_sort == 2) {
			return str_to_lower(pa.path) < str_to_lower(pb.path);
		}
		return str_to_lower(pa.name) < str_to_lower(pb.name);
	});
	ProjectEntry *selected = _pm_find(pm_selected);
	if (!selected && !order.empty() && filter.empty()) {
		pm_selected = pm_projects[order[0]].path;
		selected = &pm_projects[order[0]];
	}

	const float footer_h = ImGui::GetTextLineHeight() + ES(14);
	const float top = header_h + ES(16) + ImGui::GetFrameHeight() + ES(6) * 2 + ES(16) + (toolbar_two_rows ? toolbar_row_h : 0.0f);
	const float list_h = std::max(ImGui::GetWindowHeight() - top - footer_h - ES(12), ES(60));
	const float list_w = std::max(window_w - ES(22) * 2, ES(60));
	ImGui::SetCursorPos(ImVec2(ES(22), top));
	ImGui::PushStyleColor(ImGuiCol_ChildBg, col(palette.frame));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ES(8), ES(8)));
	ImGui::BeginChild("##projects", ImVec2(list_w, list_h), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PopStyleVar();
	if (order.empty()) {
		// --- Liste vide ---
		const char *title = pm_projects.empty() ? "Aucun projet pour l'instant" : "Aucun projet ne correspond au filtre";
		const char *hint = pm_projects.empty() ? "Créez votre premier projet, ou importez un dossier contenant un fichier project.mex." : "Modifiez ou effacez le texte du champ de recherche.";
		const float avail_w = ImGui::GetContentRegionAvail().x;
		ImGui::Dummy(ImVec2(0, std::max(ES(20), list_h * 0.28f)));
		ImGui::PushFont(nullptr, style.FontSizeBase * 1.5f);
		ImGui::PushTextWrapPos(ES(8) + avail_w);
		ImGui::SetCursorPosX(std::max((avail_w - ImGui::CalcTextSize(title).x) * 0.5f, 0.0f) + ES(8));
		ImGui::TextUnformatted(title);
		ImGui::PopFont();
		ImGui::SetCursorPosX(std::max((avail_w - ImGui::CalcTextSize(hint).x) * 0.5f, 0.0f) + ES(8));
		ImGui::TextDisabled("%s", hint);
		ImGui::PopTextWrapPos();
		if (pm_projects.empty()) {
			ImGui::Dummy(ImVec2(0, ES(10)));
			ImGui::SetCursorPosX(std::max((avail_w - ES(220)) * 0.5f, 0.0f) + ES(8));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(14), ES(9)));
			if (_accent_button(ICON_PLUS "  Créer un projet", std::min(ES(220), avail_w))) {
				pm_dialog = PM_DIALOG_CREATE;
				pm_dialog_open_request = true;
				pm_error.clear();
			}
			ImGui::PopStyleVar();
		}
	} else if (pm_layout == 1) {
		// --- Grille : plusieurs dossiers par ligne ---
		const float avail_w = ImGui::GetContentRegionAvail().x;
		const float cell_w = std::min(ES(260), (avail_w - ES(12)) / 3.0f);
		const float cell_h = ES(92);
		int col = 0;
		for (int index : order) {
			if (col > 0) {
				ImGui::SameLine(0.0f, ES(12));
			}
			if (col >= 3) {
				ImGui::NewLine();
				col = 0;
			}
			_draw_project_folder(pm_projects[index], ImVec2(cell_w, cell_h), true);
			col++;
		}
	} else {
		// --- Liste : un dossier par ligne ---
		const float row_w = ImGui::GetContentRegionAvail().x;
		for (int index : order) {
			_draw_project_folder(pm_projects[index], ImVec2(row_w, ES(72)), false);
		}
	}
	ImGui::EndChild();
	ImGui::PopStyleColor();

	// --- Pied de page ---
	ImGui::SetCursorPos(ImVec2(ES(22), ImGui::GetWindowHeight() - footer_h - ES(2)));
	if (!pm_error.empty() && pm_dialog == PM_DIALOG_NONE) {
		ImGui::TextColored(col(palette.error), ICON_WARNING "  %s", pm_error.c_str());
	} else {
		const int count = (int)pm_projects.size();
		if (count > 1) {
			ImGui::TextDisabled("%d projets  ·  MEX %s", count, MEX_VERSION);
		} else {
			ImGui::TextDisabled("%d projet  ·  MEX %s", count, MEX_VERSION);
		}
	}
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
	ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(std::min(ES(620), viewport->WorkSize.x - ES(40)), 0));
	const char *titles[] = { "", ICON_PLUS "  Créer un projet###PmDialog", ICON_FOLDER_OPEN "  Importer un projet###PmDialog", ICON_RENAME "  Renommer le projet###PmDialog" };
	bool open = true;
	if (!ImGui::BeginPopupModal(titles[pm_dialog], &open, ImGuiWindowFlags_NoSavedSettings)) {
		if (!ImGui::IsPopupOpen("###PmDialog")) {
			pm_dialog = PM_DIALOG_NONE;
		}
		return;
	}
	const float label_w = ES(140);
	const float button_w = ES(140);
	const float browse_w = ES(120);
	auto row = [&](const char *p_label) {
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(p_label);
		ImGui::SameLine(label_w);
	};
	bool confirm = false;
	bool close = !open;
	const char *confirm_label = "Valider";

	if (pm_dialog == PM_DIALOG_CREATE) {
		confirm_label = "Créer et modifier";
		row("Nom du projet");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		confirm |= ImGui::InputText("##name", &pm_new_name, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		row("Emplacement");
		ImGui::SetNextItemWidth(-browse_w - style.ItemSpacing.x);
		ImGui::InputText("##parent", &pm_new_parent);
		ImGui::SameLine();
		if (ImGui::Button(ICON_FOLDER_OPEN "  Parcourir", ImVec2(browse_w, 0))) {
			_browse_dir("Dossier où créer le projet", pm_new_parent, [this](const String &p_dir) { pm_new_parent = p_dir; });
		}
		const String name = str_strip(pm_new_name);
		row("");
		ImGui::TextDisabled("Le projet sera créé dans : %s", name.empty() ? "..." : path_join(pm_new_parent, name).c_str());

		// Modèles de départ : trois cartes (couleurs du thème).
		ImGui::Dummy(ImVec2(0, ES(4)));
		ImGui::TextUnformatted("Modèle de départ");
		struct Template {
			const char *icon, *title, *text;
		};
		const Template templates[3] = {
			{ ICON_FILE, "Projet vide", "Aucune scène : vous partez d'une page blanche." },
			{ ICON_VIEW_2D, "Jeu 2D", "Une scène 2D avec une caméra et un titre." },
			{ ICON_VIEW_3D, "Jeu 3D", "Un sol, un cube, une caméra, un soleil et un ciel." },
		};
		const float card_w = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x * 2) / 3.0f;
		const float card_h = ES(112);
		for (int i = 0; i < 3; i++) {
			if (i > 0) {
				ImGui::SameLine();
			}
			ImGui::PushID(i);
			const ImVec2 pos = ImGui::GetCursorScreenPos();
			if (ImGui::InvisibleButton("##template", ImVec2(card_w, card_h))) {
				pm_template = i;
			}
			const bool hovered = ImGui::IsItemHovered();
			const bool current = pm_template == i;
			ImDrawList *dl = ImGui::GetWindowDrawList();
			const ImVec2 end(pos.x + card_w, pos.y + card_h);
			dl->AddRectFilled(pos, end, u32(current ? palette.accent : (hovered ? palette.bg_light : palette.frame)), current ? ES(0.16f * 255) : ES(8));
			dl->AddRect(pos, end, u32(current ? palette.accent : palette.border), ES(8), 0, current ? ES(2) : 1.0f);
			ImGui::PushFont(nullptr, style.FontSizeBase * 1.7f);
			dl->AddText(ImVec2(pos.x + ES(12), pos.y + ES(10)), u32(current ? palette.accent : palette.text_dim), templates[i].icon);
			ImGui::PopFont();
			dl->AddText(ImVec2(pos.x + ES(12), pos.y + ES(46)), u32(palette.text), templates[i].title);
			ImGui::PushFont(nullptr, style.FontSizeBase * 0.86f);
			dl->AddText(nullptr, 0.0f, ImVec2(pos.x + ES(12), pos.y + ES(68)), u32(palette.text_dim), templates[i].text, nullptr, card_w - ES(24));
			ImGui::PopFont();
			ImGui::PopID();
		}
	} else if (pm_dialog == PM_DIALOG_IMPORT) {
		confirm_label = "Importer et modifier";
		ImGui::TextWrapped("Indiquez le dossier du projet (celui qui contient le fichier %s).", ProjectSettings::PROJECT_FILE);
		ImGui::Dummy(ImVec2(0, ES(2)));
		row("Dossier du projet");
		ImGui::SetNextItemWidth(-browse_w - style.ItemSpacing.x);
		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		confirm |= ImGui::InputText("##open_path", &pm_open_path, ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::SameLine();
		if (ImGui::Button(ICON_FOLDER_OPEN "  Parcourir", ImVec2(browse_w, 0))) {
			_browse_dir("Dossier du projet à importer", pm_open_path.empty() ? pm_new_parent : pm_open_path, [this](const String &p_dir) { pm_open_path = p_dir; });
		}
	} else if (pm_dialog == PM_DIALOG_RENAME) {
		confirm_label = "Renommer";
		row("Nouveau nom");
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		confirm |= ImGui::InputText("##rename", &pm_new_name, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		ImGui::TextDisabled("Seul le nom affiché change : le dossier du projet garde le sien.");
	}

	if (!pm_error.empty()) {
		ImGui::Dummy(ImVec2(0, ES(2)));
		ImGui::PushStyleColor(ImGuiCol_Text, col(palette.error));
		ImGui::TextWrapped(ICON_WARNING "  %s", pm_error.c_str());
		ImGui::PopStyleColor();
	}
	ImGui::Dummy(ImVec2(0, ES(6)));
	const float confirm_w = std::max(button_w, ImGui::CalcTextSize(confirm_label).x + style.FramePadding.x * 2 + ES(16));
	ImGui::SetCursorPosX(ImGui::GetWindowWidth() - button_w - confirm_w - style.ItemSpacing.x - style.WindowPadding.x);
	if (ImGui::Button("Annuler", ImVec2(button_w, 0))) {
		close = true;
	}
	ImGui::SameLine();
	confirm |= _accent_button(confirm_label, confirm_w);

	if (confirm) {
		if (pm_dialog == PM_DIALOG_CREATE) {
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
		} else if (pm_dialog == PM_DIALOG_IMPORT) {
			String dir = str_strip(pm_open_path);
			if (path_get_file(dir) == ProjectSettings::PROJECT_FILE) {
				dir = path_get_base_dir(dir); // le fichier project.mex lui-même a été indiqué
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
		} else if (pm_dialog == PM_DIALOG_RENAME) {
			const String name = str_strip(pm_new_name);
			ProjectEntry *project = _pm_find(pm_selected);
			if (name.empty()) {
				pm_error = "Le nom du projet est vide.";
			} else if (project) {
				// Seule la clé application/name est réécrite ; le reste du fichier est conservé.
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
	_draw_dir_browser();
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
