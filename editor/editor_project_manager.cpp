// Gestionnaire de projets : la page d'accueil de l'éditeur.
//
// Conception « MEX Studio » — style terminal / hacker, PLAT : fonds profonds, accent
// VERT, aucun arrondi, aucun conteneur inutile, aucun dégradé / flou / glow.
// Typographie monospace. Mot-symbole MEX en effet glitch animé (hero uniquement).
// Deux pages distinctes : « Mes projets » (vide si l'utilisateur n'a encore rien créé)
// et « Projets démo » (livrés avec le moteur). Aucune disposition Godot.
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
// Identité « MEX Studio » — PLAT, accent VERT, aucun arrondi, aucun dégradé.
// ---------------------------------------------------------------------------
inline ImVec4 _hex(uint32_t p_hex) {
	return ImVec4(((p_hex >> 16) & 0xFF) / 255.0f, ((p_hex >> 8) & 0xFF) / 255.0f, (p_hex & 0xFF) / 255.0f, 1.0f);
}

struct Brand {
	ImVec4 bg;         // #0D1117 — fond profond
	ImVec4 panel;      // #161B22 — panneau
	ImVec4 elevated;   // #1F2530 — carte / élément relevé
	ImVec4 border;     // #2A3140 — séparation
	ImVec4 text;       // #E6E9F0
	ImVec4 text_dim;   // #8B93A7
	ImVec4 text_faint; // #5C6478
	ImVec4 accent;     // #3DD68C — VERT MEX (unique couleur d'accent)
	ImVec4 accent_hi;  // #5CE8B8 — vert clair, survol
	ImVec4 success;    // #4ADE80
	ImVec4 warning;    // #FBBF24
	ImVec4 error;      // #F87171
};

const Brand &brand() {
	static const Brand b = {
		_hex(0x0D1117), _hex(0x161B22), _hex(0x1F2530), _hex(0x2A3140),
		_hex(0xE6E9F0), _hex(0x8B93A7), _hex(0x5C6478),
		_hex(0x3DD68C), _hex(0x5CE8B8),
		_hex(0x4ADE80), _hex(0xFBBF24), _hex(0xF87171),
	};
	return b;
}

// ---------------------------------------------------------------------------
// Mot-symbole MEX en effet glitch animé (décalage RGB vert, jitter numérique).
// ---------------------------------------------------------------------------
void _glitch_text(ImDrawList *p_dl, const ImVec2 &p_pos, const char *p_text, ImU32 p_color, ImFont *p_font, float p_size, float p_intensity) {
	ImGui::PushFont(p_font, p_size);
	const float t = ImGui::GetTime();
	const uint32_t step = (uint32_t)(t * 14.0f);
	const float jitter = ((float)((step * 2654435761u) % 11u) - 5.0f) * 0.3f;
	const float split = p_intensity * (1.0f + (float)((step * 40211u) % 3u));
	const ImU32 echo = ImGui::ColorConvertFloat4ToU32(ImVec4(brand().accent.x, brand().accent.y, brand().accent.z, 0.55f));
	if (split > 0.4f) {
		p_dl->AddText(p_font, p_size, ImVec2(p_pos.x - split, p_pos.y + jitter), echo, p_text);
		p_dl->AddText(p_font, p_size, ImVec2(p_pos.x + split, p_pos.y - jitter), echo, p_text);
	}
	p_dl->AddText(p_font, p_size, p_pos, p_color, p_text);
	ImGui::PopFont();
}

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

// « aujourd'hui », « il y a 3 jours »...
String _relative_date(int64_t p_time) {
	if (p_time <= 0) {
		return "jamais ouvert";
	}
	const int64_t elapsed = std::max<int64_t>(0, (int64_t)std::time(nullptr) - p_time);
	if (elapsed < 90) {
		return "à l'instant";
	}
	if (elapsed < 3600) {
		return vformat("il y a %d min", (int)(elapsed / 60));
	}
	if (elapsed < 86400) {
		return vformat("il y a %d h", (int)(elapsed / 3600));
	}
	const int days = (int)(elapsed / 86400);
	if (days == 1) {
		return "hier";
	}
	if (days < 31) {
		return vformat("il y a %d jours", days);
	}
	if (days < 365) {
		return vformat("il y a %d mois", days / 30);
	}
	return days < 730 ? String("il y a 1 an") : vformat("il y a %d ans", days / 365);
}

ImTextureID _tex(const Ref<Texture2D> &p_texture) {
	return (ImTextureID)(intptr_t)RenderingServer::get_singleton()->texture_get_native(p_texture->get_rid());
}

// Texte tronqué par « … » s'il dépasse p_max_width.
void _text_ellipsis(ImDrawList *p_dl, const ImVec2 &p_pos, ImU32 p_color, const String &p_text, float p_max_width) {
	const char *begin = p_text.c_str();
	const char *end = begin + p_text.size();
	if (ImGui::CalcTextSize(begin, end).x <= p_max_width) {
		p_dl->AddText(p_pos, p_color, begin, end);
		return;
	}
	const float dots = ImGui::CalcTextSize("...").x;
	const char *start = begin;
	while (start < end && ImGui::CalcTextSize(start, end).x + dots > p_max_width) {
		start++;
		while (start < end && ((unsigned char)*start & 0xC0) == 0x80) {
			start++;
		}
	}
	p_dl->AddText(p_pos, p_color, "...");
	p_dl->AddText(ImVec2(p_pos.x + dots, p_pos.y), p_color, start, end);
}

// Bouton primaire MEX : fond vert solide, texte noir. CARRE, pas d'arrondi.
bool _primary_button(const char *p_label, const ImVec2 &p_size, bool p_disabled = false) {
	const Brand &b = brand();
	ImGui::PushStyleColor(ImGuiCol_Button, b.accent);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, b.accent_hi);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, b.accent);
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.06f, 0.10f, 0.08f, 1.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(16), ES(10)));
	bool clicked = false;
	if (p_disabled) {
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(b.accent.x, b.accent.y, b.accent.z, 0.32f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.06f, 0.10f, 0.08f, 0.6f));
		ImGui::BeginDisabled();
		clicked = ImGui::Button(p_label, p_size);
		ImGui::EndDisabled();
		ImGui::PopStyleColor(2);
	} else {
		clicked = ImGui::Button(p_label, p_size);
	}
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor(4);
	return clicked;
}

// Icône de nav sur fond « slot » CARRE, plat. Surligne l'élément actif.
void _nav_icon(const ImVec2 &p_pos, const char *p_icon, float p_size, bool p_active, bool p_hover) {
	const Brand &b = brand();
	const ImVec2 sz(p_size, p_size);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	const ImU32 bg = ImGui::ColorConvertFloat4ToU32(p_active ? ImVec4(b.accent.x, b.accent.y, b.accent.z, 0.16f) : (p_hover ? b.elevated : b.panel));
	dl->AddRectFilled(p_pos, ImVec2(p_pos.x + sz.x, p_pos.y + sz.y), bg, 0.0f);
	if (p_active) {
		dl->AddRectFilled(ImVec2(p_pos.x, p_pos.y + sz.y * 0.2f), ImVec2(p_pos.x + ES(3), p_pos.y + sz.y * 0.8f), ImGui::ColorConvertFloat4ToU32(b.accent), 0.0f);
	}
	const ImVec2 ts = ImGui::CalcTextSize(p_icon);
	dl->AddText(ImVec2(p_pos.x + (sz.x - ts.x) * 0.5f, p_pos.y + (sz.y - ts.y) * 0.5f),
		ImGui::ColorConvertFloat4ToU32(p_active ? b.accent : b.text_dim), p_icon);
}

} // namespace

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
	p_project.icon.unref();
	p_project.icon_loaded = false;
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
	const String icon = config.get_value("application", "icon", Variant(String())).as_string();
	if (!icon.empty()) {
		const String file = path_join(p_project.path, str_begins_with(icon, "res://") ? icon.substr(6) : icon);
		if (FileAccess::exists(file)) {
			const std::vector<uint8_t> bytes = FileAccess::get_file_as_bytes(file);
			Ref<Texture2D> texture;
			texture.instantiate();
			if (!bytes.empty() && texture->load_from_memory(bytes.data(), bytes.size()) == OK) {
				p_project.icon = texture;
				if (texture->get_width() == 128 && texture->get_height() == 128 && texture->get_rgba() == EditorProjectIcon::generate(p_project.name, 128)) {
					p_project.icon.unref();
				}
			}
		}
	}
	if (p_project.icon.is_null()) {
		Ref<Texture2D> texture;
		texture.instantiate();
		if (texture->load_from_memory(MEX_ICON_PNG, MEX_ICON_PNG_SIZE) == OK) {
			p_project.icon = texture;
		}
	}
	p_project.icon_loaded = true;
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
// Carte de projet — CARRE, plat, bordure seulement (pas de conteneur lourd).
// ---------------------------------------------------------------------------
void EditorNode::_draw_project_card(ProjectEntry &p_project, const ImVec2 &p_size) {
	const Brand &b = brand();
	ImGui::PushID(p_project.path.c_str());
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	const ImVec2 end(pos.x + p_size.x, pos.y + p_size.y);
	ImDrawList *dl = ImGui::GetWindowDrawList();

	ImGui::SetNextItemAllowOverlap();
	if (ImGui::InvisibleButton("##card", p_size)) {
		pm_selected = p_project.path;
	}
	const bool hovered = ImGui::IsItemHovered();
	const bool selected = pm_selected == p_project.path;

	// Bordure seulement (pas de remplissage par défaut) ; remplissage vert à la sélection.
	if (selected) {
		dl->AddRectFilled(pos, end, ImGui::ColorConvertFloat4ToU32(ImVec4(b.accent.x, b.accent.y, b.accent.z, 0.12f)), 0.0f);
	} else if (hovered) {
		dl->AddRectFilled(pos, end, ImGui::ColorConvertFloat4ToU32(b.elevated), 0.0f);
	}
	dl->AddRect(pos, end, ImGui::ColorConvertFloat4ToU32(selected ? b.accent : (hovered ? ImVec4(b.accent.x, b.accent.y, b.accent.z, 0.5f) : b.border)), 0.0f, 0, selected ? ES(2.0f) : 1.0f);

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

	// --- Icône du projet (carré, bordure) ---
	const float pad = ES(14);
	const float icon_size = ES(48);
	const ImVec2 icon_pos(pos.x + pad, pos.y + pad);
	const ImVec2 icon_end(icon_pos.x + icon_size, icon_pos.y + icon_size);
	if (p_project.missing) {
		dl->AddRect(icon_pos, icon_end, ImGui::ColorConvertFloat4ToU32(b.border), 0.0f);
		const ImVec2 ts = ImGui::CalcTextSize(ICON_WARNING);
		dl->AddText(ImVec2(icon_pos.x + (icon_size - ts.x) * 0.5f, icon_pos.y + (icon_size - ts.y) * 0.5f), ImGui::ColorConvertFloat4ToU32(b.warning), ICON_WARNING);
	} else if (p_project.icon.is_valid()) {
		dl->AddImage(_tex(p_project.icon), icon_pos, icon_end);
	} else if (logo.is_valid()) {
		dl->AddImage(_tex(logo), icon_pos, icon_end);
	}

	// --- Favori (étoile), coin haut droit ---
	{
		const ImVec2 star_pos(end.x - pad - ImGui::GetFrameHeight(), pos.y + pad);
		ImGui::SetCursorScreenPos(star_pos);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(p_project.favorite ? b.warning.x : b.text_faint.x, p_project.favorite ? b.warning.y : b.text_faint.y, p_project.favorite ? b.warning.z : b.text_faint.z, p_project.favorite ? 1.0f : 0.6f));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ES(4), ES(2)));
		if (ImGui::Button(ICON_STAR "##fav", ImVec2(ImGui::GetFrameHeight(), 0))) {
			p_project.favorite = !p_project.favorite;
			_pm_save_list();
		}
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		ImGui::SetItemTooltip(p_project.favorite ? "Retirer des favoris" : "Ajouter aux favoris");
	}

	// --- Nom et description ---
	const float text_x = icon_end.x + ES(12);
	const float text_w = end.x - pad - text_x;
	const float title_size = ImGui::GetStyle().FontSizeBase * 1.18f;
	ImGui::PushFont(nullptr, title_size);
	const float title_h = ImGui::GetTextLineHeight();
	const float text_y = pos.y + pad;
	_text_ellipsis(dl, ImVec2(text_x, text_y), ImGui::ColorConvertFloat4ToU32(p_project.missing ? b.text_dim : b.text), p_project.name, text_w);
	ImGui::PopFont();

	const String desc = p_project.missing ? "Projet introuvable" : (p_project.description.empty() ? p_project.path : p_project.description);
	ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.88f);
	ImGui::PushTextWrapPos(text_x + text_w);
	ImGui::SetCursorScreenPos(ImVec2(text_x, text_y + title_h + ES(4)));
	ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertFloat4ToU32(p_project.missing ? b.warning : b.text_dim));
	ImGui::TextWrapped("%s", desc.c_str());
	ImGui::PopStyleColor();
	ImGui::PopTextWrapPos();
	ImGui::PopFont();

	// --- Pied de carte : date + définition ---
	const float footer_y = end.y - pad - ImGui::GetTextLineHeight();
	const String date = _relative_date(p_project.last_opened);
	const String resolution = p_project.missing ? String() : vformat("%d × %d", p_project.width, p_project.height);
	const ImVec2 res_ts = ImGui::CalcTextSize(resolution.c_str());
	dl->AddText(ImVec2(pos.x + pad, footer_y), ImGui::ColorConvertFloat4ToU32(b.text_faint), date.c_str());
	if (!resolution.empty()) {
		dl->AddText(ImVec2(end.x - pad - res_ts.x, footer_y), ImGui::ColorConvertFloat4ToU32(b.text_faint), resolution.c_str());
	}

	// --- Boutons d'action au survol ---
	if (hovered && !p_project.missing) {
		const float act_h = ImGui::GetFrameHeight();
		const float act_w = ES(30);
		const ImVec2 base(end.x - pad - act_w, end.y - pad - act_h);
		ImGui::SetCursorScreenPos(base);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(b.success.x, b.success.y, b.success.z, 1.0f));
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
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(b.accent.x, b.accent.y, b.accent.z, 1.0f));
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

	ImGui::SetCursorScreenPos(ImVec2(pos.x, end.y + ES(14)));
	ImGui::Dummy(ImVec2(0, 0));
	ImGui::PopID();
}

// ---------------------------------------------------------------------------
// Interface — page d'accueil « MEX Studio » (vert, carré, plat, pas de conteneur)
// ---------------------------------------------------------------------------
void EditorNode::_draw_project_manager() {
	if (!pm_scanned) {
		pm_scanned = true;
		_pm_load_list();
		DisplayServer::get_singleton()->window_set_title("MEX - Accueil");
	}
	const Brand &b = brand();
	const ImGuiStyle &style = ImGui::GetStyle();
	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImDrawList *bg = ImGui::GetBackgroundDrawList();

	bg->AddRectFilled(viewport->Pos, ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y), ImGui::ColorConvertFloat4ToU32(b.bg));

	const float rail_w = ES(72);
	const float header_h = ES(104);
	const bool is_demos = pm_view == 1;

	// --- Rail de navigation à gauche (carré, plat) ---
	bg->AddRectFilled(ImVec2(viewport->Pos.x, viewport->Pos.y), ImVec2(viewport->Pos.x + rail_w, viewport->Pos.y + viewport->Size.y), ImGui::ColorConvertFloat4ToU32(b.panel));
	bg->AddLine(ImVec2(viewport->Pos.x + rail_w, viewport->Pos.y), ImVec2(viewport->Pos.x + rail_w, viewport->Pos.y + viewport->Size.y), ImGui::ColorConvertFloat4ToU32(b.border));

	ImGui::SetNextWindowPos(viewport->Pos);
	ImGui::SetNextWindowSize(viewport->Size);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ES(0), ES(0)));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::Begin("###ProjectManager", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);
	ImGui::PopStyleVar(3);

	// --- Marque en haut du rail : LOGO SEUL (pas de mot-symbole « MEX » en doublon) ---
	{
		const float logo_size = ES(40);
		const ImVec2 lp(viewport->Pos.x + (rail_w - logo_size) * 0.5f, viewport->Pos.y + ES(18));
		if (logo.is_valid()) {
			bg->AddImage(_tex(logo), lp, ImVec2(lp.x + logo_size, lp.y + logo_size));
		}
	}

	const float window_buttons_w = _get_window_buttons_width();
	const float window_buttons_h = ES(32);
	if (window_buttons_w > 0.0f) {
		_draw_window_buttons(0.0f, window_buttons_h);
	}

	// --- Navigation verticale (slots carrés) ---
	const float nav_size = ES(44);
	const float nav_x = viewport->Pos.x + (rail_w - nav_size) * 0.5f;
	int nav_index = 0;
	auto nav_item = [&](int p_view, const char *p_icon, const char *p_label) {
		const float ny = viewport->Pos.y + ES(118) + nav_index * (nav_size + ES(8));
		_nav_icon(ImVec2(nav_x, ny), p_icon, nav_size, pm_view == p_view, ImGui::IsMouseHoveringRect(ImVec2(nav_x, ny), ImVec2(nav_x + nav_size, ny + nav_size)));
		if (ImGui::InvisibleButton(p_label, ImVec2(nav_size, nav_size))) {
			pm_view = p_view;
			pm_selected.clear();
		}
		nav_index++;
	};
	nav_item(0, ICON_HOME, "##nav_projects");
	nav_item(1, ICON_ROCKET, "##nav_demos");
	{
		const float ny = viewport->Pos.y + ES(118) + 2 * (nav_size + ES(8)) + ES(16);
		_nav_icon(ImVec2(nav_x, ny), ICON_HELP, nav_size, false, ImGui::IsMouseHoveringRect(ImVec2(nav_x, ny), ImVec2(nav_x + nav_size, ny + nav_size)));
		if (ImGui::InvisibleButton("##nav_doc", ImVec2(nav_size, nav_size))) {
			_open_doc();
		}
		const float ny2 = ny + nav_size + ES(8);
		_nav_icon(ImVec2(nav_x, ny2), ICON_PALETTE, nav_size, false, ImGui::IsMouseHoveringRect(ImVec2(nav_x, ny2), ImVec2(nav_x + nav_size, ny2 + nav_size)));
		if (ImGui::InvisibleButton("##nav_appearance", ImVec2(nav_size, nav_size))) {
			prefs_open = true;
		}
	}
	if (window_buttons_w > 0.0f) {
		_add_caption_area(viewport->Pos.x, viewport->Pos.y, viewport->Pos.x + rail_w, viewport->Pos.y + header_h);
	}

	// --- Zone principale ---
	const ImVec2 content_pos(viewport->Pos.x + rail_w, viewport->Pos.y);
	const float content_w = viewport->Size.x - rail_w;

	// Hero : PAS DE CONTENEUR. Textes posés directement sur le fond, séparés nettement.
	{
		const float hero_pad = ES(28);
		const ImVec2 hero_pos(content_pos.x + hero_pad, content_pos.y + ES(20));
		const float hero_w = content_w - hero_pad * 2;

		const float left = hero_pos.x;
		// Ligne 1 : mot-symbole MEX glitch (grand) + tagline à sa droite.
		const float mex_size = style.FontSizeBase * 2.5f;
		ImGui::PushFont(font_mono, mex_size);
		const ImVec2 mex_ts = ImGui::CalcTextSize("MEX");
		ImGui::PopFont();
		const ImVec2 mex_pos(left, hero_pos.y + ES(22));
		_glitch_text(bg, mex_pos, "MEX", ImGui::ColorConvertFloat4ToU32(b.text), font_mono, mex_size, 1.6f);
		ImGui::PushFont(font_mono, style.FontSizeBase * 0.95f);
		const String tagline = vformat("Metoushela Engine X  ·  %s", MEX_VERSION);
		const ImVec2 tag_ts = ImGui::CalcTextSize(tagline.c_str());
		ImGui::PopFont();
		const ImVec2 tag_pos(mex_pos.x + mex_ts.x + ES(22), mex_pos.y + (mex_ts.y - tag_ts.y) * 0.5f);
		bg->AddText(font_mono, style.FontSizeBase * 0.95f, tag_pos, ImGui::ColorConvertFloat4ToU32(b.text_dim), tagline.c_str());

		// Ligne 2 : titre de page, clairement séparée sous le MEX.
		const float head_y = mex_pos.y + mex_ts.y + ES(18);
		bg->AddText(ImVec2(left - ES(22), head_y), ImGui::ColorConvertFloat4ToU32(b.accent), ">");
		bg->AddText(font_mono, style.FontSizeBase * 1.45f, ImVec2(left, head_y), ImGui::ColorConvertFloat4ToU32(b.text), is_demos ? "Projets démo" : "Mes projets");

		// Recherche + bouton Créer, à droite, alignés.
		const float search_w = ES(240);
		const float cta_w = ES(150);
		const float right_x = hero_pos.x + hero_w;
		const float mid_y = hero_pos.y + ES(24);
		{
			ImGui::SetNextWindowPos(ImVec2(right_x - cta_w - search_w - ES(12), mid_y));
			ImGui::SetNextItemWidth(search_w);
			ImGui::PushStyleColor(ImGuiCol_FrameBg, b.elevated);
			ImGui::PushStyleColor(ImGuiCol_Text, b.text);
			ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
			ImGui::InputTextWithHint("##filter", ICON_SEARCH "  Filtrer", &pm_filter);
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(2);
		}
		ImGui::SetCursorScreenPos(ImVec2(right_x - cta_w, mid_y));
		if (_primary_button(ICON_PLUS "  Créer", ImVec2(cta_w, 0))) {
			pm_dialog = PM_DIALOG_CREATE;
			pm_dialog_open_request = true;
			pm_error.clear();
		}
		ImGui::SetItemTooltip("Créer un nouveau projet");

		// Ligne de séparation fine sous le hero (pas de boîte).
		bg->AddLine(ImVec2(hero_pos.x, head_y + ImGui::GetTextLineHeight() + ES(18)), ImVec2(hero_pos.x + hero_w, head_y + ImGui::GetTextLineHeight() + ES(18)), ImGui::ColorConvertFloat4ToU32(b.border), 1.0f);
	}
	if (window_buttons_w > 0.0f) {
		_add_caption_area(content_pos.x, content_pos.y, content_pos.x + content_w - window_buttons_w, content_pos.y + header_h);
		_add_caption_area(content_pos.x + content_w - window_buttons_w, content_pos.y, content_pos.x + content_w, content_pos.y + window_buttons_h);
	}

	// --- Liste filtrée et triée ---
	const String filter = str_to_lower(str_strip(pm_filter));
	std::vector<int> order;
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
	ProjectEntry *selected = _pm_find(pm_selected);
	if (!selected && !order.empty() && filter.empty()) {
		pm_selected = pm_projects[order[0]].path;
		selected = &pm_projects[order[0]];
	}

	// --- Grille de cartes (carrées, bordure) ---
	const float grid_top = header_h + ES(30);
	const float grid_left = content_pos.x + ES(28);
	const float grid_w = content_w - ES(56);
	ImGui::SetCursorScreenPos(ImVec2(grid_left, grid_top));
	if (!order.empty()) {
		const float card_w = ES(268);
		const float gap = ES(18);
		const int cols = std::max(1, (int)((grid_w + gap) / (card_w + gap)));
		const float card_h = ES(150);
		const float rows = (int)((order.size() + cols - 1) / cols);
		const float grid_h = rows * card_h + (rows - 1) * gap;
		for (int idx = 0; idx < (int)order.size(); idx++) {
			const int col = idx % cols;
			const int row = idx / cols;
			const ImVec2 pos(grid_left + col * (card_w + gap), grid_top + row * (card_h + gap));
			ImGui::SetCursorScreenPos(pos);
			_draw_project_card(pm_projects[order[idx]], ImVec2(card_w, card_h));
		}
		ImGui::Dummy(ImVec2(0, grid_h - (rows - 1) * gap));
	} else {
		// --- État vide : icone posée directement sur le fond, pas de conteneur ---
		const float avail_w = grid_w;
		ImGui::Dummy(ImVec2(0, std::max(ES(40), (viewport->Size.y - grid_top - ES(120)) * 0.24f)));
		const float icon_size = ES(84);
		const ImVec2 icon_pos(grid_left + (avail_w - icon_size) * 0.5f, grid_top + ES(16));
		const ImVec2 ts = ImGui::CalcTextSize(ICON_ROCKET);
		bg->AddText(ImVec2(icon_pos.x + (icon_size - ts.x) * 0.5f, icon_pos.y + (icon_size - ts.y) * 0.5f), ImGui::ColorConvertFloat4ToU32(b.accent), ICON_ROCKET);

		ImGui::SetCursorScreenPos(ImVec2(grid_left, icon_pos.y + icon_size + ES(24)));
		ImGui::PushFont(font_mono, style.FontSizeBase * 1.5f);
		const char *title = is_demos ? "Aucun projet démo trouvé" : "Votre espace de création est vide";
		ImGui::PushTextWrapPos(grid_left + avail_w);
		ImGui::SetCursorPosX(std::max((avail_w - ImGui::CalcTextSize(title).x) * 0.5f, 0.0f));
		ImGui::TextUnformatted(title);
		ImGui::PopFont();
		ImGui::SetCursorPosX(std::max((avail_w - ImGui::CalcTextSize(is_demos ? "Le moteur ne livre aucun projet démo sur cette installation." : "Créez votre premier projet, ou importez un dossier contenant un fichier project.mex.").x) * 0.5f, 0.0f));
		ImGui::TextDisabled("%s", is_demos ? "Le moteur ne livre aucun projet démo sur cette installation." : "Créez votre premier projet, ou importez un dossier contenant un fichier project.mex.");
		ImGui::PopTextWrapPos();
		if (!is_demos) {
			ImGui::Dummy(ImVec2(0, ES(14)));
			ImGui::SetCursorPosX(std::max((avail_w - ES(200)) * 0.5f, 0.0f));
			if (_primary_button(ICON_PLUS "  Créer un projet", ImVec2(ES(200), 0))) {
				pm_dialog = PM_DIALOG_CREATE;
				pm_dialog_open_request = true;
				pm_error.clear();
			}
		}
	}

	// --- Pied de page : tri + compteur ---
	{
		const float footer_h = ImGui::GetTextLineHeight() + ES(16);
		const ImVec2 fp(grid_left, viewport->Pos.y + viewport->Size.y - footer_h);
		const char *sorts[] = { "Dernière ouverture", "Nom", "Chemin" };
		ImGui::SetCursorScreenPos(fp);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(b.text_faint.x, b.text_faint.y, b.text_faint.z, 1.0f));
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("> Trier par");
		ImGui::SameLine(ES(86));
		ImGui::SetNextItemWidth(ES(180));
		if (ImGui::BeginCombo("##sort", sorts[std::clamp(pm_sort, 0, 2)])) {
			for (int i = 0; i < 3; i++) {
				if (ImGui::Selectable(sorts[i], pm_sort == i)) {
					pm_sort = i;
					_pm_save_list();
				}
			}
			ImGui::EndCombo();
		}
		const int count = (int)order.size();
		const String count_str = vformat("%d %s  ·  MEX %s", count, count == 1 ? "projet" : "projets", MEX_VERSION);
		const ImVec2 cts = ImGui::CalcTextSize(count_str.c_str());
		bg->AddText(ImVec2(viewport->Pos.x + viewport->Size.x - ES(28) - cts.x, fp.y), ImGui::ColorConvertFloat4ToU32(b.text_faint), count_str.c_str());
		ImGui::PopStyleColor();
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
			dl->AddRect(pos, end, ImGui::ColorConvertFloat4ToU32(current ? brand().accent : brand().border), 0.0f, 0, current ? ES(2.0f) : 1.0f);
			if (current) {
				dl->AddRectFilled(pos, end, ImGui::ColorConvertFloat4ToU32(ImVec4(brand().accent.x, brand().accent.y, brand().accent.z, 0.10f)), 0.0f);
			}
			ImGui::PushFont(nullptr, style.FontSizeBase * 1.7f);
			dl->AddText(ImVec2(pos.x + ES(12), pos.y + ES(10)), ImGui::ColorConvertFloat4ToU32(current ? brand().accent : brand().text_dim), templates[i].icon);
			ImGui::PopFont();
			dl->AddText(ImVec2(pos.x + ES(12), pos.y + ES(46)), ImGui::ColorConvertFloat4ToU32(brand().text), templates[i].title);
			ImGui::PushFont(nullptr, style.FontSizeBase * 0.86f);
			dl->AddText(nullptr, 0.0f, ImVec2(pos.x + ES(12), pos.y + ES(68)), ImGui::ColorConvertFloat4ToU32(brand().text_dim), templates[i].text, nullptr, card_w - ES(24));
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
		} else if (pm_dialog == PM_DIALOG_RENAME) {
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
