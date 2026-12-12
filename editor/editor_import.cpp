// Importer des fichiers de l'ordinateur dans le projet, et visionneuse de modèles 3D.
#include "editor_node.h"

#include "core/config/project_settings.h"
#include "core/io/builtin_importers.h"
#include "core/io/file_access.h"
#include "core/io/import_pipeline.h"
#include "core/io/resource_loader.h"
#include "core/string/ustring.h"
#include "editor_i18n.h"
#include "editor_ui.h"
#include "scene/3d/node_3d.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/3d/visual_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/resources/gltf_loader.h"
#include "scene/resources/mesh.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

namespace fs = std::filesystem;
using EditorUI::col;
using EditorUI::u32;

String _size_text(uint64_t p_bytes) {
	if (p_bytes < 1024) {
		return vformat("%d o", (int)p_bytes);
	}
	if (p_bytes < 1024 * 1024) {
		return vformat("%.1f Ko", (double)p_bytes / 1024.0);
	}
	return vformat("%.1f Mo", (double)p_bytes / (1024.0 * 1024.0));
}

String _generic(const fs::path &p_path) {
	return p_path.generic_string();
}

String _home_dir() {
	const char *home = SDL_getenv("USERPROFILE");
	if (!home || !*home) {
		home = SDL_getenv("HOME");
	}
	return home && *home ? str_replace(home, "\\", "/") : String();
}

// Dossiers proposés dans la colonne de gauche : ceux qui existent sur cet ordinateur.
std::vector<std::pair<String, String>> _shortcuts() {
	std::vector<std::pair<String, String>> result;
	std::error_code ec;
	const String home = _home_dir();
	if (!home.empty()) {
		result.push_back({ "Dossier personnel", home });
		static const char *names[][2] = {
			{ "Bureau", "Desktop" }, { "Bureau", "Bureau" }, { "Bureau", "OneDrive/Desktop" }, { "Bureau", "OneDrive/Bureau" },
			{ "Documents", "Documents" }, { "Téléchargements", "Downloads" }, { "Téléchargements", "Téléchargements" },
			{ "Images", "Pictures" }, { "Images", "Images" }, { "Musique", "Music" }, { "Musique", "Musique" }, { "Vidéos", "Videos" },
		};
		for (const auto &name : names) {
			const String dir = home + "/" + name[1];
			bool known = false;
			for (const auto &entry : result) {
				known = known || entry.first == name[0];
			}
			if (!known && fs::is_directory(fs::u8path(dir), ec)) {
				result.push_back({ name[0], dir });
			}
		}
	}
#ifdef _WIN32
	const DWORD drives = GetLogicalDrives();
	for (int i = 0; i < 26; i++) {
		if (drives & (1u << i)) {
			const String drive = String(1, (char)('A' + i)) + ":/";
			result.push_back({ String("Disque ") + (char)('A' + i) + ":", drive });
		}
	}
#else
	result.push_back({ "Ordinateur", "/" });
	for (const char *mount : { "/media", "/mnt", "/Volumes" }) {
		if (fs::is_directory(mount, ec)) {
			result.push_back({ mount, mount });
		}
	}
#endif
	return result;
}

bool _extension_matches(const String &p_name, const std::vector<String> &p_extensions) {
	if (p_extensions.empty()) {
		return true;
	}
	const String ext = path_get_extension(p_name);
	return std::find(p_extensions.begin(), p_extensions.end(), ext) != p_extensions.end();
}

// Fichiers nommés par un .gltf (tampons .bin, images) : ils doivent le suivre dans le projet.
std::vector<String> _gltf_dependencies(const String &p_path) {
	std::vector<String> result;
	const String text = FileAccess::get_file_as_string(p_path);
	size_t at = 0;
	while ((at = text.find("\"uri\"", at)) != String::npos) {
		const size_t open = text.find('"', text.find(':', at + 5));
		const size_t close = open == String::npos ? String::npos : text.find('"', open + 1);
		if (close == String::npos) {
			break;
		}
		const String uri = text.substr(open + 1, close - open - 1);
		if (!uri.empty() && !str_begins_with(uri, "data:") && uri.find("://") == String::npos) {
			result.push_back(uri);
		}
		at = close + 1;
	}
	return result;
}

} // namespace

// ---------------------------------------------------------------------------
// Fenêtre « Importer depuis l'ordinateur »
// ---------------------------------------------------------------------------
void EditorNode::_open_pc_dialog(const String &p_title, const std::vector<String> &p_extensions, bool p_multiple, std::function<void(const std::vector<String> &)> p_callback) {
	pc_dialog.open_request = true;
	pc_dialog.title = p_title;
	pc_dialog.extensions = p_extensions;
	pc_dialog.multiple = p_multiple;
	pc_dialog.callback = std::move(p_callback);
	pc_dialog.selected.clear();
	pc_dialog.filter.clear();
	pc_dialog.message.clear();
	std::error_code ec;
	if (pc_dialog.dir.empty() || !fs::is_directory(fs::u8path(pc_dialog.dir), ec)) {
		// Première ouverture : le dossier des téléchargements, sinon le dossier personnel.
		const String home = _home_dir();
		pc_dialog.dir = home.empty() ? String("/") : home;
		for (const char *name : { "Downloads", "Téléchargements" }) {
			if (!home.empty() && fs::is_directory(fs::u8path(home + "/" + name), ec)) {
				pc_dialog.dir = home + "/" + name;
				break;
			}
		}
	}
	pc_dialog.dir_input = pc_dialog.dir;
	pc_dialog.dirty = true;
}

void EditorNode::_import_from_pc(const String &p_dest_dir) {
	const String dest = p_dest_dir.empty() ? String("res://") : p_dest_dir;
	_open_pc_dialog(EditorI18n::tr("Importer dans") + " " + dest, {}, true, [this, dest](const std::vector<String> &p_paths) {
		_import_files(p_paths, dest);
	});
}

void EditorNode::_import_image_setting(const String &p_setting, bool *) {
	const String setting = p_setting;
	_open_pc_dialog(EditorI18n::tr("Choisir une image sur l'ordinateur"), { "png", "jpg", "jpeg", "bmp", "tga" }, false, [this, setting](const std::vector<String> &p_paths) {
		const std::vector<String> created = _import_files(p_paths, "res://");
		if (!created.empty()) {
			ProjectSettings::get_singleton()->set_setting(setting, Variant(created[0]));
			if (ProjectSettings::get_singleton()->save() != OK) {
				print_error("Impossible d'enregistrer les paramètres du projet.");
			}
			_apply_project_settings();
		}
	});
}

std::vector<String> EditorNode::_import_files(const std::vector<String> &p_paths, const String &p_dest_dir) {
	std::vector<String> created;
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!project_loaded || !ps) {
		return created;
	}
	std::error_code ec;
	const String dest_res = str_ends_with(p_dest_dir, "/") ? p_dest_dir : p_dest_dir + "/";
	const fs::path dest_dir = fs::u8path(ps->globalize_path(dest_res));
	const fs::path project_dir = fs::weakly_canonical(fs::u8path(ps->get_resource_path()), ec);
	mex::io::ImportRegistry import_registry;
	mex::io::register_builtin_importers(import_registry);
	const mex::io::ImportPipeline import_pipeline(import_registry);
	fs::create_directories(dest_dir, ec);
	int failures = 0;
	// Copie un fichier ; un fichier différent déjà présent sous ce nom n'est pas écrasé.
	auto copy_file = [&](const fs::path &p_from, const fs::path &p_to_dir, const String &p_res_dir, bool p_rename) -> String {
		fs::path target = p_to_dir / p_from.filename();
		if (fs::exists(target, ec)) {
			if (fs::equivalent(p_from, target, ec)) {
				return p_res_dir + _generic(p_from.filename()); // déjà dans ce dossier du projet
			}
			if (p_rename) {
				for (int i = 2; i < 1000 && fs::exists(target, ec); i++) {
					target = p_to_dir / fs::u8path(_generic(p_from.stem()) + "_" + std::to_string(i) + _generic(p_from.extension()));
				}
			}
		}
		fs::create_directories(p_to_dir, ec);
		ec.clear();
		const auto importer = import_registry.find(p_from);
		if (importer) {
			const mex::io::ImportResult result = import_pipeline.run(p_from, target);
			if (!result.success) {
				failures++;
				print_error("Import impossible : " + _generic(p_from) + " (" + result.error + ")");
				return String();
			}
		} else {
			fs::copy_file(p_from, target, fs::copy_options::overwrite_existing, ec);
		}
		if (ec) {
			failures++;
			print_error("Import impossible : " + _generic(p_from) + " (" + ec.message() + ")");
			return String();
		}
		return p_res_dir + _generic(target.filename());
	};
	for (const String &path : p_paths) {
		const fs::path source = fs::u8path(path);
		if (fs::is_directory(source, ec)) {
			// Dossier entier : même arborescence dans le projet (un dossier du projet lui-même est refusé).
			const fs::path canonical = fs::weakly_canonical(source, ec);
			const String canonical_text = _generic(canonical), project_text = _generic(project_dir);
			if (canonical_text == project_text || str_begins_with(project_text + "/", canonical_text + "/")) {
				print_warning("Ce dossier contient le projet : il n'est pas importé (" + path + ").");
				continue;
			}
			const String folder = _generic(source.filename().empty() ? source.parent_path().filename() : source.filename());
			int count = 0;
			for (fs::recursive_directory_iterator it(source, fs::directory_options::skip_permission_denied, ec), end; it != end && !ec; it.increment(ec)) {
				if (!it->is_regular_file(ec)) {
					continue;
				}
				const fs::path relative = fs::relative(it->path().parent_path(), source, ec);
				const String sub = _generic(relative) == "." ? String() : _generic(relative) + "/";
				const String res = copy_file(it->path(), dest_dir / fs::u8path(folder) / relative, dest_res + folder + "/" + sub, false);
				if (!res.empty()) {
					created.push_back(res);
					count++;
				}
			}
			print_line(vformat("Dossier importé : %s%s (%d fichiers)", dest_res.c_str(), folder.c_str(), count));
			continue;
		}
		if (!fs::is_regular_file(source, ec)) {
			failures++;
			print_error("Fichier introuvable : " + path);
			continue;
		}
		const String res = copy_file(source, dest_dir, dest_res, true);
		if (res.empty()) {
			continue;
		}
		created.push_back(res);
		print_line("Fichier importé : " + res);
		if (path_get_extension(path) == "gltf") {
			for (const String &uri : _gltf_dependencies(path)) {
				const fs::path dependency = source.parent_path() / fs::u8path(uri);
				if (fs::is_regular_file(dependency, ec)) {
					const fs::path relative = fs::u8path(uri).parent_path();
					copy_file(dependency, dest_dir / relative, dest_res + (relative.empty() ? String() : _generic(relative) + "/"), false);
				} else {
					print_warning("Le modèle " + path_get_file(path) + " nomme un fichier absent : " + uri);
				}
			}
		}
	}
	if (!created.empty()) {
		fs_dirty = true;
		fs_selected = created.back();
		_clear_previews();
	}
	return created;
}

void EditorNode::_handle_dropped_files() {
	if (dropped_files.empty()) {
		return;
	}
	const std::vector<String> files = dropped_files;
	dropped_files.clear();
	if (project_loaded) {
		const String dest = pref_files_grid ? fs_current_dir : String("res://");
		_defer([this, files, dest]() { _import_files(files, dest); });
		return;
	}
	// Page d'accueil : un dossier de projet déposé est ajouté à la liste.
	_defer([this, files]() {
		bool added = false;
		for (const String &file : files) {
			std::error_code ec;
			fs::path dir = fs::u8path(file);
			if (!fs::is_directory(dir, ec)) {
				dir = dir.parent_path();
			}
			if (fs::is_regular_file(dir / "project.mex", ec)) {
				added = _pm_add(_generic(dir), true) != nullptr || added;
			}
		}
		if (added) {
			_pm_save_list();
		}
	});
}

void EditorNode::_draw_pc_dialog() {
	_handle_dropped_files();
	if (pc_dialog.open_request) {
		pc_dialog.open_request = false;
		ImGui::OpenPopup("###PcDialog");
	}
	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(EditorUI::dialog_size(820, 560), ImGuiCond_Appearing);
	const String window_title = String(ICON_DOWNLOAD "  ") + pc_dialog.title + "###PcDialog";
	bool open = true;
	if (!ImGui::BeginPopupModal(window_title.c_str(), &open, ImGuiWindowFlags_NoSavedSettings)) {
		return;
	}
	PcDialog &dialog = pc_dialog;
	std::error_code ec;
	String go_to;

	// --- Barre du haut : dossier parent, chemin, filtre ---
	if (ImGui::Button(ICON_ARROW_UP "##pc_up")) {
		const fs::path parent = fs::u8path(dialog.dir).parent_path();
		if (!parent.empty()) {
			go_to = _generic(parent);
		}
	}
	ImGui::SetItemTooltip("Dossier parent");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ES(230));
	if (ImGui::InputText("##pc_dir", &dialog.dir_input, ImGuiInputTextFlags_EnterReturnsTrue)) {
		go_to = str_replace(dialog.dir_input, "\\", "/");
	}
	ImGui::SetItemTooltip("Chemin du dossier : on peut le coller ici, puis Entrée");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(-FLT_MIN);
	ImGui::InputTextWithHint("##pc_filter", ICON_SEARCH "  Filtrer", &dialog.filter);

	const float footer_h = ImGui::GetFrameHeightWithSpacing() * 2.0f + ImGui::GetStyle().ItemSpacing.y;
	// --- Colonne de gauche : raccourcis ---
	ImGui::BeginChild("##pc_places", ImVec2(ES(190), -footer_h), ImGuiChildFlags_Borders);
	for (const auto &place : _shortcuts()) {
		const String label = String(str_begins_with(place.first, "Disque") || place.first == "Ordinateur" ? ICON_HARD_DRIVE : ICON_FOLDER) + "  " + EditorI18n::tr(place.first);
		if (ImGui::Selectable(label.c_str(), dialog.dir == place.second)) {
			go_to = place.second;
		}
	}
	ImGui::EndChild();
	ImGui::SameLine();

	// --- Liste des fichiers ---
	if (dialog.dirty) {
		dialog.dirty = false;
		dialog.items.clear();
		dialog.message.clear();
		fs::directory_iterator it(fs::u8path(dialog.dir), fs::directory_options::skip_permission_denied, ec);
		if (ec) {
			dialog.message = "Dossier illisible : " + String(ec.message());
		} else {
			for (fs::directory_iterator end; it != end && !ec; it.increment(ec)) {
				PcDialog::Item item;
				item.name = _generic(it->path().filename());
				if (item.name.empty() || item.name[0] == '.') {
					continue;
				}
				std::error_code item_ec;
				item.is_dir = it->is_directory(item_ec);
				if (!item.is_dir) {
					if (!it->is_regular_file(item_ec) || !_extension_matches(item.name, dialog.extensions)) {
						continue;
					}
					item.size = (uint64_t)it->file_size(item_ec);
				}
				dialog.items.push_back(item);
			}
			std::sort(dialog.items.begin(), dialog.items.end(), [](const PcDialog::Item &a, const PcDialog::Item &b) {
				return a.is_dir != b.is_dir ? a.is_dir : str_to_lower(a.name) < str_to_lower(b.name);
			});
		}
	}
	bool accept = false;
	ImGui::BeginChild("##pc_files", ImVec2(0, -footer_h), ImGuiChildFlags_Borders);
	if (!dialog.message.empty()) {
		ImGui::TextColored(col(palette.error), "%s", dialog.message.c_str());
	} else if (dialog.items.empty()) {
		ImGui::TextDisabled("Aucun fichier de ce type dans ce dossier.");
	}
	for (const PcDialog::Item &item : dialog.items) {
		if (!dialog.filter.empty() && !str_match_nocase(item.name, dialog.filter)) {
			continue;
		}
		ImGui::PushID(item.name.c_str());
		const bool selected = dialog.selected.count(item.name) > 0;
		const String label = String(item.is_dir ? ICON_FOLDER : _file_icon(item.name)) + "  " + item.name;
		ImGui::PushStyleColor(ImGuiCol_Text, col(item.is_dir ? palette.warning : _file_color(item.name)));
		const bool clicked = ImGui::Selectable(label.c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_DontClosePopups);
		ImGui::PopStyleColor();
		if (!item.is_dir) {
			const String size = _size_text(item.size);
			ImGui::SameLine(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(size.c_str()).x);
			ImGui::TextDisabled("%s", size.c_str());
		}
		if (clicked) {
			if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
				if (item.is_dir) {
					go_to = path_join(dialog.dir, item.name);
				} else {
					dialog.selected = { item.name };
					accept = true;
				}
			} else if (dialog.multiple && ImGui::GetIO().KeyCtrl) {
				if (selected) {
					dialog.selected.erase(item.name);
				} else {
					dialog.selected.insert(item.name);
				}
			} else {
				dialog.selected = { item.name };
			}
		}
		ImGui::PopID();
	}
	ImGui::EndChild();

	// --- Bas : sélection et boutons ---
	if (dialog.selected.empty()) {
		ImGui::TextDisabled("%s", dialog.multiple ? "Choisissez un ou plusieurs fichiers (Ctrl + clic pour en ajouter), ou un dossier entier." : "Choisissez un fichier.");
	} else if (dialog.selected.size() == 1) {
		ImGui::TextUnformatted(dialog.selected.begin()->c_str());
	} else {
		ImGui::Text("%d éléments sélectionnés", (int)dialog.selected.size());
	}
	ImGui::BeginDisabled(dialog.selected.empty());
	if (_accent_button(ICON_DOWNLOAD "  Importer", ES(170))) {
		accept = true;
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	// Échap ferme la fenêtre, sauf pendant la saisie d'un chemin ou d'un filtre (Échap y annule la saisie).
	const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsAnyItemActive();
	if (ImGui::Button("Annuler", ImVec2(ES(120), 0)) || !open || escape) {
		ImGui::CloseCurrentPopup();
	}
	if (accept && !dialog.selected.empty()) {
		// Un dossier seul sélectionné puis « Importer » : le dossier entier est importé.
		std::vector<String> paths;
		for (const String &name : dialog.selected) {
			paths.push_back(path_join(dialog.dir, name));
		}
		auto callback = dialog.callback;
		_defer([callback, paths]() {
			if (callback) {
				callback(paths);
			}
		});
		ImGui::CloseCurrentPopup();
	}
	if (!go_to.empty()) {
		if (fs::is_directory(fs::u8path(go_to), ec)) {
			dialog.dir = go_to;
			dialog.dir_input = go_to;
			dialog.selected.clear();
			dialog.dirty = true;
		} else {
			dialog.message = "Dossier introuvable : " + go_to;
		}
	}
	ImGui::EndPopup();
}

// ---------------------------------------------------------------------------
// Visionneuse de modèles 3D
// ---------------------------------------------------------------------------
Node *EditorNode::_add_model_to_scene(const String &p_path, Node *p_parent) {
	if (!p_parent) {
		return nullptr;
	}
	const String ext = path_get_extension(p_path);
	const String node_name = str_capitalize(path_get_basename(path_get_file(p_path)));
	Ref<ArrayMesh> array_mesh = ResourceLoader::load(p_path);
	GLTFData gltf;
	const bool animated = ext != "obj" && array_mesh.is_valid() && gltf_load(p_path, gltf) == OK && (gltf.has_skins || !gltf.clips.empty());
	Node *created = nullptr;
	if (animated) {
		created = _create_node("Skeleton3D", p_parent);
		if (created) {
			created->set("source", Variant(p_path));
			created->set_name(node_name);
			if (Node *mesh_node = _create_node("MeshInstance3D", created)) {
				mesh_node->set("mesh", Variant(ResourceLoader::load(p_path)));
				mesh_node->set_name("Maillage");
			}
		}
	} else {
		created = _create_node("MeshInstance3D", p_parent);
		if (created) {
			created->set("mesh", Variant(ResourceLoader::load(p_path)));
			created->set_name(node_name);
		}
	}
	if (created) {
		_mark_modified();
	}
	return created;
}

void EditorNode::_close_model_viewer() {
	ModelViewer &viewer = model_viewer;
	RenderingServer3D *rs3d = RenderingServer3D::get_singleton();
	if (rs3d) {
		for (RID *rid : { &viewer.key_light, &viewer.fill_light, &viewer.viewport }) {
			if (rid->is_valid()) {
				rs3d->free_rid(*rid);
			}
			*rid = RID();
		}
	}
	if (viewer.root) {
		memdelete(viewer.root);
		viewer.root = nullptr;
	}
	if (viewer.tree) {
		memdelete(viewer.tree);
		viewer.tree = nullptr;
	}
	viewer.skeleton = nullptr;
	viewer.open = false;
	viewer.width = viewer.height = 0;
}

void EditorNode::_open_model_viewer(const String &p_path) {
	if (model_viewer.open && model_viewer.path == p_path) {
		model_viewer.focus = true;
		return;
	}
	_close_model_viewer();
	ModelViewer &viewer = model_viewer;
	const float yaw = viewer.yaw, pitch = viewer.pitch;
	viewer = ModelViewer();
	viewer.yaw = yaw;
	viewer.pitch = pitch;
	viewer.open = true;
	viewer.focus = true;
	viewer.path = p_path;
	std::error_code ec;
	viewer.file_size = (uint64_t)fs::file_size(fs::u8path(ProjectSettings::get_singleton()->globalize_path(p_path)), ec);

	RenderingServer3D *rs3d = RenderingServer3D::get_singleton();
	if (!rs3d || !rs3d->is_available()) {
		viewer.error = "Le rendu 3D n'est pas disponible sur cet ordinateur.";
		return;
	}
	Ref<ArrayMesh> mesh = ResourceLoader::load(p_path);
	if (mesh.is_null()) {
		viewer.error = "Ce fichier n'a pas pu être lu comme un modèle 3D.";
		return;
	}
	viewer.vertices = mesh->get_vertex_count();
	viewer.triangles = (int)mesh->get_indices().size() / 3;
	const AABB box = mesh->get_aabb();
	viewer.dimensions = box.size;
	viewer.center = box.get_center();
	viewer.radius = std::max((real_t)0.01, box.size.length() * 0.5f);

	const String ext = path_get_extension(p_path);
	GLTFData gltf;
	const bool is_gltf = ext != "obj" && gltf_load(p_path, gltf) == OK;
	if (is_gltf) {
		viewer.textured = !gltf.texture.empty();
		viewer.skinned = gltf.has_skins;
		for (const GLTFData::Clip &clip : gltf.clips) {
			viewer.clips.push_back({ clip.name, clip.length, (int)clip.tracks.size() });
		}
		for (const GLTFData::Bone &bone : gltf.bones) {
			int depth = 0;
			for (int parent = bone.parent; parent >= 0 && parent < (int)gltf.bones.size() && depth < 64; parent = gltf.bones[parent].parent) {
				depth++;
			}
			viewer.bones.push_back({ bone.name, depth });
		}
	}

	// Une petite scène à part : le squelette (s'il y en a un) et le maillage.
	viewer.tree = memnew(SceneTree(true));
	Node3D *root = memnew(Node3D);
	root->set_name("Apercu");
	viewer.root = root;
	MeshInstance3D *instance = memnew(MeshInstance3D);
	instance->set_name("Maillage");
	instance->set("mesh", Variant(mesh));
	if (is_gltf && (gltf.has_skins || !gltf.clips.empty())) {
		Skeleton3D *skeleton = memnew(Skeleton3D);
		skeleton->set_name("Squelette");
		skeleton->set_source(p_path);
		skeleton->set_blend_time(0.15f);
		skeleton->add_child(instance);
		root->add_child(skeleton);
		viewer.skeleton = skeleton;
	} else {
		root->add_child(instance);
	}
	{
		ScriptingDisabledScope no_scripts;
		viewer.tree->get_root()->add_child(root);
	}
	RenderingServer3D::LightData key;
	key.energy = 1.25f;
	key.color = Color(1.0f, 0.97f, 0.92f, 1.0f);
	viewer.key_light = rs3d->light_create(viewer.tree->get_scenario());
	rs3d->light_set_data(viewer.key_light, key);
	RenderingServer3D::LightData fill;
	fill.energy = 0.35f;
	fill.color = Color(0.75f, 0.85f, 1.0f, 1.0f);
	viewer.fill_light = rs3d->light_create(viewer.tree->get_scenario());
	rs3d->light_set_data(viewer.fill_light, fill);
	viewer.tree->process(0.0);
}

// Appelé une fois par image, hors du parcours de l'interface (voir _render_previews).
void EditorNode::_render_model_viewer() {
	ModelViewer &viewer = model_viewer;
	RenderingServer3D *rs3d = RenderingServer3D::get_singleton();
	if (!viewer.open || !viewer.tree || !rs3d || viewer.width < 8 || viewer.height < 8) {
		return;
	}
	const double delta = std::min((double)ImGui::GetIO().DeltaTime, 0.1);
	if (viewer.auto_rotate) {
		viewer.yaw += (float)delta * 0.6f;
	}
	if (viewer.skeleton) {
		viewer.skeleton->set_loop(viewer.loop);
		viewer.skeleton->set_speed_scale(viewer.speed);
		if (viewer.playing && !viewer.skeleton->is_playing()) {
			viewer.playing = false; // animation jouée une fois : terminée
		}
	}
	viewer.tree->process(viewer.playing ? delta : 0.0);

	if (!viewer.viewport.is_valid()) {
		viewer.viewport = rs3d->viewport_create(viewer.width, viewer.height);
	} else {
		const Size2 size = rs3d->viewport_get_size(viewer.viewport);
		if ((int)size.x != viewer.width || (int)size.y != viewer.height) {
			rs3d->viewport_set_size(viewer.viewport, viewer.width, viewer.height);
		}
	}
	const float fov = 40.0f;
	RenderingServer3D::CameraData camera;
	camera.fov = fov;
	camera.transform.basis = Basis::from_euler(Vector3(viewer.pitch, viewer.yaw, 0));
	const real_t distance = viewer.radius / std::sin(Math::deg_to_rad(fov) * 0.5f) * 1.08f * viewer.zoom;
	camera.transform.origin = viewer.center + camera.transform.basis.get_column(2) * distance;
	camera.z_near = std::max((real_t)0.001, distance * 0.01f);
	camera.z_far = distance + viewer.radius * 6.0f;
	rs3d->light_set_transform(viewer.key_light, Transform3D(camera.transform.basis * Basis::from_euler(Vector3(-0.75f, 0.65f, 0)), Vector3()));
	rs3d->light_set_transform(viewer.fill_light, Transform3D(camera.transform.basis * Basis::from_euler(Vector3(0.35f, -2.2f, 0)), Vector3()));
	RenderingServer3D::RenderExtras extras;
	extras.use_environment = false;
	extras.fallback_background = palette.dark ? Color(0.115f, 0.12f, 0.15f, 1.0f) : Color(0.80f, 0.81f, 0.85f, 1.0f);
	rs3d->render(viewer.viewport, viewer.tree->get_scenario(), camera, extras);
}

void EditorNode::_draw_model_viewer() {
	ModelViewer &viewer = model_viewer;
	if (!viewer.open) {
		return;
	}
	if (!project_loaded) {
		_close_model_viewer();
		return;
	}
	if (viewer.focus) {
		viewer.focus = false;
		ImGui::SetNextWindowFocus();
	}
	const ImGuiViewport *main_viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(main_viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(EditorUI::dialog_size(900, 600), ImGuiCond_Appearing);
	bool open = true;
	const String title = String(ICON_FILE_MESH "  ") + EditorI18n::tr("Aperçu 3D") + "  ·  " + path_get_file(viewer.path) + "###ModelViewer";
	if (!ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
		ImGui::End();
		if (!open) {
			_close_model_viewer();
		}
		return;
	}
	if (!viewer.error.empty()) {
		ImGui::TextColored(col(palette.error), "%s", viewer.error.c_str());
		ImGui::TextDisabled("%s", viewer.path.c_str());
		ImGui::End();
		if (!open) {
			_close_model_viewer();
		}
		return;
	}
	const float side_w = ES(300);
	const ImVec2 avail = ImGui::GetContentRegionAvail();
	const float view_w = std::max(ES(160), avail.x - side_w - ImGui::GetStyle().ItemSpacing.x);
	const float bar_h = ImGui::GetFrameHeightWithSpacing();

	// --- Vue 3D : glisser pour tourner, molette pour zoomer ---
	ImGui::BeginChild("##model_view", ImVec2(view_w, avail.y), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	const ImVec2 size(view_w, std::max(ES(120), avail.y - bar_h));
	const float density = std::max(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f);
	viewer.width = std::clamp((int)(size.x * density), 16, 4096);
	viewer.height = std::clamp((int)(size.y * density), 16, 4096);
	ImGui::InvisibleButton("##orbit", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
	if (ImGui::IsItemActive()) {
		const ImVec2 drag = ImGui::GetIO().MouseDelta;
		viewer.yaw -= drag.x * 0.01f;
		viewer.pitch = std::clamp(viewer.pitch - drag.y * 0.01f, -1.5f, 1.5f);
	}
	if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0.0f) {
		viewer.zoom = std::clamp(viewer.zoom * (ImGui::GetIO().MouseWheel > 0 ? 0.9f : 1.1f), 0.15f, 6.0f);
	}
	ImDrawList *dl = ImGui::GetWindowDrawList();
	const ImVec2 end(pos.x + size.x, pos.y + size.y);
	RenderingServer3D *rs3d = RenderingServer3D::get_singleton();
	if (viewer.viewport.is_valid() && rs3d) {
		const RID texture = rs3d->viewport_get_texture(viewer.viewport);
		dl->AddImageRounded((ImTextureID)(intptr_t)RenderingServer::get_singleton()->texture_get_native(texture), pos, end, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, ES(6));
	} else {
		dl->AddRectFilled(pos, end, u32(palette.bg_dark), ES(6));
	}
	dl->AddRect(pos, end, u32(palette.border), ES(6));
	if (ImGui::Button(ICON_FOCUS "  Recadrer")) {
		viewer.zoom = 1.0f;
		viewer.yaw = 0.6f;
		viewer.pitch = -0.25f;
	}
	ImGui::SameLine();
	ImGui::Checkbox("Rotation automatique", &viewer.auto_rotate);
	ImGui::SameLine();
	ImGui::TextDisabled("Glisser : tourner   ·   Molette : zoom");
	ImGui::EndChild();
	ImGui::SameLine();

	// --- Colonne de droite : propriétés, animations, os ---
	ImGui::BeginChild("##model_side", ImVec2(0, avail.y));
	ImGui::SeparatorText("Propriétés");
	auto property = [&](const char *p_name, const String &p_value) {
		ImGui::TextDisabled("%s", EditorI18n::tr(p_name).c_str());
		ImGui::SameLine(ES(118));
		ImGui::TextUnformatted(p_value.c_str());
	};
	property("Fichier", path_get_file(viewer.path));
	property("Format", str_to_upper(path_get_extension(viewer.path)));
	property("Taille", _size_text(viewer.file_size));
	property("Sommets", vformat("%d", viewer.vertices));
	property("Triangles", vformat("%d", viewer.triangles));
	property("Dimensions", vformat("%.2f × %.2f × %.2f", (double)viewer.dimensions.x, (double)viewer.dimensions.y, (double)viewer.dimensions.z));
	property("Texture", EditorI18n::tr(viewer.textured ? "Incluse dans le fichier" : "Aucune (couleurs du modèle)"));
	property("Peau", EditorI18n::tr(viewer.skinned ? "Oui (modèle articulé)" : "Non"));
	property("Os", vformat("%d", (int)viewer.bones.size()));
	property("Animations", vformat("%d", (int)viewer.clips.size()));
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("%s", viewer.path.c_str());
	ImGui::PopTextWrapPos();

	ImGui::SeparatorText("Animations");
	if (viewer.clips.empty() || !viewer.skeleton) {
		ImGui::TextDisabled("Ce modèle n'a pas d'animation.");
	} else {
		if (ImGui::Button(viewer.playing ? ICON_PAUSE "  Pause###model_play" : ICON_PLAY "  Lire###model_play", ImVec2(ES(100), 0))) {
			if (viewer.playing) {
				viewer.playing = false;
			} else {
				if (viewer.animation.empty()) {
					viewer.animation = viewer.clips[0].name;
				}
				if (!viewer.skeleton->is_playing() || viewer.skeleton->get_current_animation() != viewer.animation) {
					viewer.skeleton->play(viewer.animation);
				}
				viewer.playing = true;
			}
		}
		ImGui::SameLine();
		ImGui::Checkbox("En boucle", &viewer.loop);
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::SliderFloat("##model_speed", &viewer.speed, 0.1f, 3.0f, "Vitesse × %.2f");
		const float length = (float)viewer.skeleton->get_animation_length(viewer.animation);
		if (!viewer.animation.empty() && length > 0) {
			float time = (float)viewer.skeleton->get_current_animation_position();
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::SliderFloat("##model_time", &time, 0.0f, length, "%.2f s")) {
				if (viewer.skeleton->get_current_animation() != viewer.animation || !viewer.skeleton->is_playing()) {
					viewer.skeleton->play(viewer.animation);
				}
				viewer.skeleton->seek(time);
				viewer.playing = false;
			}
		}
		ImGui::BeginChild("##model_clips", ImVec2(0, std::min(ES(190), ImGui::GetTextLineHeightWithSpacing() * (float)viewer.clips.size() + ES(10))), ImGuiChildFlags_Borders);
		for (const ModelViewer::Clip &clip : viewer.clips) {
			const String label = vformat("%s##clip", clip.name.c_str());
			if (ImGui::Selectable(label.c_str(), viewer.animation == clip.name)) {
				viewer.animation = clip.name;
				viewer.skeleton->play(clip.name);
				viewer.playing = true;
			}
			const String info = vformat("%.2f s", (double)clip.length);
			ImGui::SameLine(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(info.c_str()).x);
			ImGui::TextDisabled("%s", info.c_str());
		}
		ImGui::EndChild();
		if (!viewer.animation.empty()) {
			if (ImGui::Button(ICON_COPY "  Copier le nom de l'animation")) {
				ImGui::SetClipboardText(viewer.animation.c_str());
			}
			ImGui::SetItemTooltip("En script : $Squelette.play(\"%s\")", viewer.animation.c_str());
		}
	}

	if (!viewer.bones.empty() && ImGui::CollapsingHeader("Os du squelette")) {
		ImGui::BeginChild("##model_bones", ImVec2(0, ES(170)), ImGuiChildFlags_Borders);
		for (const auto &bone : viewer.bones) {
			ImGui::Indent(ES(10) * (float)bone.second + 0.01f);
			ImGui::TextUnformatted(bone.first.c_str());
			ImGui::Unindent(ES(10) * (float)bone.second + 0.01f);
		}
		ImGui::EndChild();
		ImGui::TextDisabled("Un BoneAttachment3D suit un os (arme dans la main...).");
	}

	ImGui::SeparatorText("Utiliser");
	ImGui::BeginDisabled(!scene_root);
	if (_accent_button(ICON_PLUS "  Ajouter à la scène", ImGui::GetContentRegionAvail().x)) {
		const String path = viewer.path;
		_defer([this, path]() {
			Node *selected = _get_selected();
			_add_model_to_scene(path, selected ? selected : scene_root);
		});
	}
	ImGui::EndDisabled();
	ImGui::SetItemTooltip("Crée un MeshInstance3D (ou un Skeleton3D et son maillage pour un modèle animé)\nsous le nœud sélectionné.");
	if (ImGui::Button(ICON_COPY "  Copier le chemin", ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
		ImGui::SetClipboardText(viewer.path.c_str());
	}
	ImGui::EndChild();
	ImGui::End();
	if (!open) {
		_close_model_viewer();
	}
}
