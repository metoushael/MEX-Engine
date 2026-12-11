#include "editor_export.h"

#include "core/config/project_settings.h"
#include "core/io/config_file.h"
#include "core/io/file_access.h"
#include "core/io/pack.h"
#include "core/os/os.h"
#include "core/string/ustring.h"
#include "editor/editor_export_tools.h"
#include "modules/pont/pont.h"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

const char *EditorExport::PRESETS_FILE = "export_presets.cfg";

namespace {

const char *PLATFORM_WINDOWS = "Windows Desktop";
const char *PLATFORM_LINUX = "Linux";
const char *PLATFORM_MACOS = "macOS";
const char *PLATFORM_WEB = "Web";
const char *PLATFORM_ANDROID = "Android";

// Supprime un fichier de travail à la sortie de la fonction, quelle que soit l'issue.
struct TemporaryFile {
	fs::path path;
	~TemporaryFile() {
		if (!path.empty()) {
			std::error_code ec;
			fs::remove(path, ec);
		}
	}
};

String _generic(const fs::path &p_path) {
	return str_replace(p_path.lexically_normal().u8string(), "\\", "/");
}

// Nom de fichier sûr à partir du nom du jeu.
String _file_name(const String &p_name) {
	String out;
	for (unsigned char c : p_name) {
		if (std::isalnum(c) || c == '-' || c == '_' || c >= 0x80) {
			out += (char)c;
		} else if (c == ' ' && !out.empty() && out.back() != '_') {
			out += '_';
		}
	}
	while (!out.empty() && out.back() == '_') {
		out.pop_back();
	}
	return out.empty() ? String("jeu") : out;
}

// Dossier des modèles et nom de l'exécutable pour un système.
String _platform_id(const String &p_platform) {
	if (p_platform == PLATFORM_WINDOWS) {
		return "windows-x86_64";
	}
	if (p_platform == PLATFORM_WEB) {
		return "web-wasm32";
	}
	if (p_platform == PLATFORM_ANDROID) {
		return "android";
	}
	return p_platform == PLATFORM_MACOS ? "macos-universal" : "linux-x86_64";
}

String _template_name(const String &p_platform) {
	if (p_platform == PLATFORM_WEB) {
		return "mex-jeu.js";
	}
	if (p_platform == PLATFORM_ANDROID) {
		return "mex-jeu.apk";
	}
	return p_platform == PLATFORM_WINDOWS ? "mex-jeu.exe" : "mex-jeu";
}

String _base64(const std::vector<uint8_t> &p_data) {
	static const char *alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	String out;
	out.reserve((p_data.size() + 2) / 3 * 4);
	for (size_t i = 0; i < p_data.size(); i += 3) {
		const uint32_t a = p_data[i];
		const uint32_t b = i + 1 < p_data.size() ? p_data[i + 1] : 0;
		const uint32_t c = i + 2 < p_data.size() ? p_data[i + 2] : 0;
		const uint32_t triple = (a << 16) | (b << 8) | c;
		out += alphabet[(triple >> 18) & 63];
		out += alphabet[(triple >> 12) & 63];
		out += i + 1 < p_data.size() ? alphabet[(triple >> 6) & 63] : '=';
		out += i + 2 < p_data.size() ? alphabet[triple & 63] : '=';
	}
	return out;
}

// Comparaison avec jokers, portée de String::match de Godot (core/string/ustring.cpp).
bool _wildcard(const char *p_pattern, const char *p_text) {
	switch (*p_pattern) {
		case '\0':
			return !*p_text;
		case '*':
			return _wildcard(p_pattern + 1, p_text) || (*p_text && _wildcard(p_pattern, p_text + 1));
		case '?':
			return *p_text && *p_text != '.' && _wildcard(p_pattern + 1, p_text + 1);
		default:
			return std::tolower((unsigned char)*p_pattern) == std::tolower((unsigned char)*p_text) && _wildcard(p_pattern + 1, p_text + 1);
	}
}

void _make_executable(const fs::path &p_path) {
	std::error_code ec;
	fs::permissions(p_path, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
}

String _xml(const String &p_text) {
	String out;
	for (char c : p_text) {
		switch (c) {
			case '&':
				out += "&amp;";
				break;
			case '<':
				out += "&lt;";
				break;
			case '>':
				out += "&gt;";
				break;
			default:
				out += c;
		}
	}
	return out;
}

} // namespace

std::vector<String> EditorExport::get_platforms() {
	return { PLATFORM_WINDOWS, PLATFORM_LINUX, PLATFORM_MACOS, PLATFORM_WEB, PLATFORM_ANDROID };
}

const char *EditorExport::get_android_platform() {
	return PLATFORM_ANDROID;
}

String EditorExport::get_effective_name(const ExportPreset &p_preset) {
	const String name = str_strip(p_preset.app_name);
	return name.empty() ? GLOBAL_GET("application/name").as_string() : name;
}

String EditorExport::get_effective_version(const ExportPreset &p_preset) {
	String version = str_strip(p_preset.app_version);
	if (version.empty()) {
		version = str_strip(GLOBAL_GET("application/version").as_string());
	}
	return version.empty() ? String("1.0") : version;
}

String EditorExport::get_effective_icon(const String &p_project_dir, const ExportPreset &p_preset) {
	String icon = str_strip(p_preset.app_icon);
	if (icon.empty()) {
		icon = GLOBAL_GET("application/icon").as_string();
	}
	if (icon.empty()) {
		return String();
	}
	if (str_begins_with(icon, "res://")) {
		icon = path_join(p_project_dir, icon.substr(6));
	} else if (fs::u8path(icon).is_relative()) {
		icon = path_join(p_project_dir, icon);
	}
	return FileAccess::exists(icon) ? icon : String();
}

const char *EditorExport::get_web_platform() {
	return PLATFORM_WEB;
}

String EditorExport::get_web_page_url(const String &p_project_dir, const ExportPreset &p_preset) {
	if (p_preset.platform != PLATFORM_WEB || !p_preset.embed_pck || str_strip(p_preset.export_path).empty()) {
		return String();
	}
	fs::path target = fs::u8path(str_strip(p_preset.export_path));
	if (target.is_relative()) {
		target = fs::u8path(p_project_dir) / target;
	}
	std::error_code ec;
	target = fs::absolute(target, ec).lexically_normal();
	if (target.extension() != ".html" && target.extension() != ".htm") {
		target += ".html";
	}
	if (!fs::is_regular_file(target, ec)) {
		return String();
	}
	// Chemin en adresse : barres obliques, caractères spéciaux encodés (« C:/Mes jeux » -> « /C:/Mes%20jeux »).
	const String path = _generic(target);
	String url = "file://";
	if (path.empty() || path[0] != '/') {
		url += '/';
	}
	for (unsigned char c : path) {
		if (std::isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~' || c == ':') {
			url += (char)c;
		} else {
			static const char *hex = "0123456789ABCDEF";
			url += '%';
			url += hex[c >> 4];
			url += hex[c & 15];
		}
	}
	return url;
}

String EditorExport::get_host_platform() {
#if defined(_WIN32)
	return PLATFORM_WINDOWS;
#elif defined(__APPLE__)
	return PLATFORM_MACOS;
#else
	return PLATFORM_LINUX;
#endif
}

ExportPreset EditorExport::make_preset(const String &p_platform, const String &p_game_name) {
	ExportPreset preset;
	preset.name = p_platform;
	preset.platform = p_platform;
	const String name = _file_name(p_game_name);
	// Un sous-dossier par système, et les extensions habituelles de Godot.
	if (p_platform == PLATFORM_WINDOWS) {
		preset.export_path = "export/windows/" + name + ".exe";
	} else if (p_platform == PLATFORM_MACOS) {
		preset.export_path = "export/macos/" + name + ".app";
	} else if (p_platform == PLATFORM_WEB) {
		// Un seul fichier par défaut : la page s'ouvre d'un double-clic, sans serveur web.
		preset.export_path = "export/web/" + name + ".html";
		preset.embed_pck = true;
	} else if (p_platform == PLATFORM_ANDROID) {
		preset.export_path = "export/android/" + name + ".apk";
	} else {
		preset.export_path = "export/linux/" + name + ".x86_64";
	}
	String id;
	if (p_platform == PLATFORM_ANDROID) {
		// Identifiant d'application Android : lettres sans accent, chiffres et « _ ».
		for (unsigned char c : name) {
			if (c < 0x80 && std::isalnum(c)) {
				id += (char)std::tolower(c);
			}
		}
		if (id.empty() || std::isdigit((unsigned char)id[0])) {
			id = "jeu" + id;
		}
	} else {
		for (unsigned char c : name) {
			id += std::isalnum(c) ? (char)std::tolower(c) : '-';
		}
	}
	preset.bundle_identifier = "com.exemple." + id;
	return preset;
}

std::vector<ExportPreset> EditorExport::load_presets(const String &p_project_dir) {
	std::vector<ExportPreset> presets;
	const String path = path_join(p_project_dir, PRESETS_FILE);
	ConfigFile config;
	if (!FileAccess::exists(path) || config.load(path) != OK) {
		return presets;
	}
	for (int i = 0;; i++) {
		const String section = "preset." + itos(i);
		if (!config.has_section_key(section, "name")) {
			break;
		}
		ExportPreset preset;
		preset.name = config.get_value(section, "name", Variant("")).as_string();
		preset.platform = config.get_value(section, "platform", Variant(PLATFORM_LINUX)).as_string();
		if (preset.platform == "Linux/X11") {
			preset.platform = PLATFORM_LINUX; // nom de Godot 3
		}
		preset.export_path = config.get_value(section, "export_path", Variant("")).as_string();
		preset.include_filter = config.get_value(section, "include_filter", Variant("")).as_string();
		preset.exclude_filter = config.get_value(section, "exclude_filter", Variant("")).as_string();
		const String options = section + ".options";
		preset.custom_template = config.get_value(options, "custom_template/release", Variant("")).as_string();
		preset.embed_pck = config.get_value(options, "binary_format/embed_pck", Variant(false)).as_bool();
		preset.bundle_identifier = config.get_value(options, "application/bundle_identifier", Variant("")).as_string();
		preset.app_name = config.get_value(options, "application/product_name", Variant("")).as_string();
		preset.app_version = config.get_value(options, "application/file_version", Variant("")).as_string();
		preset.app_icon = config.get_value(options, "application/icon", Variant("")).as_string();
		preset.company = config.get_value(options, "application/company_name", Variant("")).as_string();
		preset.copyright = config.get_value(options, "application/copyright", Variant("")).as_string();
		preset.description = config.get_value(options, "application/file_description", Variant("")).as_string();
		preset.version_code = std::max(1, (int)config.get_value(options, "version/code", Variant(1)).as_int());
		preset.keystore = config.get_value(options, "keystore/release", Variant("")).as_string();
		presets.push_back(preset);
	}
	return presets;
}

Error EditorExport::save_presets(const String &p_project_dir, const std::vector<ExportPreset> &p_presets) {
	ConfigFile config;
	for (size_t i = 0; i < p_presets.size(); i++) {
		const ExportPreset &preset = p_presets[i];
		const String section = "preset." + itos((int64_t)i);
		config.set_value(section, "name", Variant(preset.name));
		config.set_value(section, "platform", Variant(preset.platform));
		config.set_value(section, "runnable", Variant(preset.platform == get_host_platform()));
		config.set_value(section, "export_filter", Variant("all_resources"));
		config.set_value(section, "include_filter", Variant(preset.include_filter));
		config.set_value(section, "exclude_filter", Variant(preset.exclude_filter));
		config.set_value(section, "export_path", Variant(preset.export_path));
		const String options = section + ".options";
		config.set_value(options, "custom_template/release", Variant(preset.custom_template));
		config.set_value(options, "binary_format/embed_pck", Variant(preset.embed_pck));
		if (preset.platform == PLATFORM_MACOS || preset.platform == PLATFORM_ANDROID) {
			config.set_value(options, "application/bundle_identifier", Variant(preset.bundle_identifier));
		}
		config.set_value(options, "application/product_name", Variant(preset.app_name));
		config.set_value(options, "application/file_version", Variant(preset.app_version));
		config.set_value(options, "application/icon", Variant(preset.app_icon));
		config.set_value(options, "application/company_name", Variant(preset.company));
		config.set_value(options, "application/copyright", Variant(preset.copyright));
		if (preset.platform == PLATFORM_WINDOWS) {
			config.set_value(options, "application/file_description", Variant(preset.description));
		}
		if (preset.platform == PLATFORM_ANDROID) {
			config.set_value(options, "version/code", Variant(preset.version_code));
			config.set_value(options, "keystore/release", Variant(preset.keystore));
		}
	}
	return config.save(path_join(p_project_dir, PRESETS_FILE));
}

String EditorExport::get_template_hint(const String &p_platform) {
	const String editor = OS::get_singleton()->get_executable_path();
	return path_join(path_join(path_join(path_get_base_dir(editor), "templates"), _platform_id(p_platform)), _template_name(p_platform));
}

// --- Modèles incorporés à l'éditeur ---
namespace {
struct EmbeddedTemplate {
	String id;
	uint64_t offset = 0;
	uint64_t size = 0;
};
const uint64_t TEMPLATE_TRAILER = 8 + 32 + 4;

std::vector<EmbeddedTemplate> _read_embedded_templates(const String &p_executable) {
	std::vector<EmbeddedTemplate> list;
	std::ifstream file(fs::u8path(p_executable), std::ios::binary);
	if (!file) {
		return list;
	}
	file.seekg(0, std::ios::end);
	uint64_t end = (uint64_t)file.tellg();
	// Les modèles se suivent à la fin du fichier ; on remonte de l'un à l'autre.
	while (end > TEMPLATE_TRAILER) {
		unsigned char trailer[TEMPLATE_TRAILER];
		file.seekg((std::streamoff)(end - TEMPLATE_TRAILER));
		if (!file.read((char *)trailer, TEMPLATE_TRAILER) || memcmp(trailer + 40, "MEXT", 4) != 0) {
			break;
		}
		EmbeddedTemplate entry;
		for (int i = 7; i >= 0; i--) {
			entry.size = (entry.size << 8) | trailer[i];
		}
		if (entry.size == 0 || entry.size > end - TEMPLATE_TRAILER) {
			break;
		}
		entry.id = String((const char *)trailer + 8, strnlen((const char *)trailer + 8, 32));
		entry.offset = end - TEMPLATE_TRAILER - entry.size;
		list.push_back(entry);
		end = entry.offset;
	}
	return list;
}
} // namespace

std::vector<String> EditorExport::get_embedded_templates(const String &p_executable) {
	std::vector<String> ids;
	for (const EmbeddedTemplate &entry : _read_embedded_templates(p_executable)) {
		ids.push_back(entry.id);
	}
	return ids;
}

bool EditorExport::embed_templates(const String &p_editor, const String &p_output, const std::vector<std::pair<String, String>> &p_templates, String &r_message) {
	std::error_code ec;
	// On repart de l'éditeur nu : des modèles déjà incorporés ne sont pas recopiés.
	uint64_t editor_size = (uint64_t)fs::file_size(fs::u8path(p_editor), ec);
	if (ec) {
		r_message = "Éditeur illisible : " + p_editor;
		return false;
	}
	for (const EmbeddedTemplate &entry : _read_embedded_templates(p_editor)) {
		editor_size = std::min(editor_size, entry.offset);
	}
	std::ifstream editor(fs::u8path(p_editor), std::ios::binary);
	std::vector<char> data((size_t)editor_size);
	if (!editor.read(data.data(), (std::streamsize)editor_size)) {
		r_message = "Éditeur illisible : " + p_editor;
		return false;
	}
	editor.close();
	for (const auto &entry : p_templates) {
		if (entry.first.empty() || entry.first.size() > 31) {
			r_message = "Identifiant de système invalide : " + entry.first;
			return false;
		}
		std::ifstream file(fs::u8path(entry.second), std::ios::binary);
		const std::vector<char> content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		if (!file || content.empty()) {
			r_message = "Modèle illisible : " + entry.second;
			return false;
		}
		data.insert(data.end(), content.begin(), content.end());
		const uint64_t size = content.size();
		for (int i = 0; i < 8; i++) {
			data.push_back((char)((size >> (8 * i)) & 0xff));
		}
		char id[32] = {};
		memcpy(id, entry.first.c_str(), entry.first.size());
		data.insert(data.end(), id, id + 32);
		data.insert(data.end(), { 'M', 'E', 'X', 'T' });
	}
	std::ofstream out(fs::u8path(p_output), std::ios::binary | std::ios::trunc);
	out.write(data.data(), (std::streamsize)data.size());
	out.close();
	if (!out) {
		r_message = "Impossible d'écrire : " + p_output;
		return false;
	}
	// Mêmes droits que l'éditeur d'origine (exécutable sous Linux et macOS).
	fs::permissions(fs::u8path(p_output), fs::status(fs::u8path(p_editor), ec).permissions(), ec);
	r_message = p_output + " : " + std::to_string(p_templates.size()) + " modèle(s) incorporé(s), " + std::to_string(data.size() / 1024) + " Ko";
	return true;
}

String EditorExport::extract_embedded_template(const String &p_platform) {
	const String editor = OS::get_singleton()->get_executable_path();
	const String id = _platform_id(p_platform);
	for (const EmbeddedTemplate &entry : _read_embedded_templates(editor)) {
		if (entry.id != id) {
			continue;
		}
		char *pref = SDL_GetPrefPath("Metoushela", "MEX");
		if (!pref) {
			return String();
		}
		// Un dossier par version : un modèle d'une autre version de MEX n'est jamais réutilisé.
		const String dir = path_join(path_join(String(pref) + "modeles_incorpores", MEX_VERSION), id);
		SDL_free(pref);
		const String target = path_join(dir, _template_name(p_platform));
		std::error_code ec;
		if (fs::is_regular_file(fs::u8path(target), ec) && (uint64_t)fs::file_size(fs::u8path(target), ec) == entry.size) {
			return target;
		}
		fs::create_directories(fs::u8path(dir), ec);
		std::ifstream file(fs::u8path(editor), std::ios::binary);
		std::vector<char> content((size_t)entry.size);
		file.seekg((std::streamoff)entry.offset);
		if (!file.read(content.data(), (std::streamsize)entry.size)) {
			return String();
		}
		std::ofstream out(fs::u8path(target), std::ios::binary | std::ios::trunc);
		out.write(content.data(), (std::streamsize)content.size());
		out.close();
		if (!out) {
			return String();
		}
		fs::permissions(fs::u8path(target), fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, ec);
		return target;
	}
	return String();
}

namespace {
struct TemplateVersionEntry {
	uintmax_t size = 0;
	fs::file_time_type time;
	String version;
};
std::unordered_map<std::string, TemplateVersionEntry> template_versions;
std::unordered_map<std::string, String> template_rejections;
} // namespace

String EditorExport::get_template_version(const String &p_path) {
	std::error_code ec;
	const fs::path path = fs::u8path(p_path);
	const uintmax_t size = fs::file_size(path, ec);
	if (ec) {
		return String();
	}
	const fs::file_time_type time = fs::last_write_time(path, ec);
	auto found = template_versions.find(p_path);
	if (found != template_versions.end() && found->second.size == size && found->second.time == time) {
		return found->second.version;
	}
	TemplateVersionEntry entry;
	entry.size = size;
	entry.time = time;
	// Le repère est assemblé ici pour ne pas figurer tel quel dans l'éditeur.
	const std::string needle = std::string("MEX-MODELE-") + "VERSION" + ":";
	std::ifstream file(path, std::ios::binary);
	std::string block(1 << 20, '\0');
	std::string carry;
	while (file && entry.version.empty()) {
		file.read(block.data(), (std::streamsize)block.size());
		const std::streamsize count = file.gcount();
		if (count <= 0) {
			break;
		}
		const std::string data = carry + block.substr(0, (size_t)count);
		size_t at = 0;
		while ((at = data.find(needle, at)) != std::string::npos) {
			const size_t start = at + needle.size();
			const size_t end = data.find(';', start);
			if (end != std::string::npos && end > start && end - start <= 24) {
				const std::string version = data.substr(start, end - start);
				bool plausible = true;
				for (char c : version) {
					plausible = plausible && (std::isalnum((unsigned char)c) || c == '.' || c == '-' || c == '+');
				}
				if (plausible) {
					entry.version = version;
					break;
				}
			}
			at = start;
		}
		carry = data.size() > 64 ? data.substr(data.size() - 64) : data;
	}
	template_versions[p_path] = entry;
	return entry.version;
}

bool EditorExport::check_template_version(const String &p_platform, const String &p_path, String &r_reason) {
	const String version = get_template_version(p_path);
	if (version == MEX_VERSION) {
		return true;
	}
	if (version.empty() && p_platform == PLATFORM_MACOS) {
		return true; // paquet .app compressé : le repère n'y est pas lisible
	}
	r_reason = version.empty() ? String("modèle d'une ancienne version de MEX (antérieure à 0.16)") : "modèle de MEX " + version + ", alors que cet éditeur est en version " MEX_VERSION;
	return false;
}

String EditorExport::get_rejected_templates(const String &p_platform) {
	auto found = template_rejections.find(p_platform);
	return found == template_rejections.end() ? String() : found->second;
}

String EditorExport::find_template(const String &p_platform) {
	std::error_code ec;
	std::vector<String> candidates;
	candidates.push_back(get_template_hint(p_platform));
	if (char *pref = SDL_GetPrefPath("Metoushela", "MEX")) {
		candidates.push_back(path_join(path_join(String(pref) + "export_templates", _platform_id(p_platform)), _template_name(p_platform)));
		SDL_free(pref);
	}
	const String editor = OS::get_singleton()->get_executable_path();
	// Modèle incorporé à l'éditeur (éditeur distribué en un seul fichier).
	const String embedded = extract_embedded_template(p_platform);
	if (!embedded.empty()) {
		candidates.push_back(embedded);
	}
	if (p_platform == get_host_platform() && !editor.empty()) {
		// Même système : « mex-jeu » livré à côté de l'éditeur, sinon l'éditeur lui-même.
		candidates.push_back(path_join(path_get_base_dir(editor), _template_name(p_platform)));
		candidates.push_back(editor);
	}
	// Un modèle d'une autre version que l'éditeur est écarté : le jeu exporté ne se comporterait
	// pas comme dans l'éditeur (un vieux « mex-jeu » resté à côté d'un éditeur mis à jour, par
	// exemple, ne sait pas lire les textures des modèles glTF).
	String rejected;
	String chosen;
	for (const String &candidate : candidates) {
		if (fs::is_regular_file(fs::u8path(candidate), ec)) {
			String reason;
			if (check_template_version(p_platform, candidate, reason)) {
				chosen = candidate;
				break;
			}
			rejected += "  " + candidate + " : " + reason + "\n";
		}
	}
	template_rejections[p_platform] = rejected;
	return chosen;
}

bool EditorExport::match_filter(const String &p_path, const String &p_filter_list) {
	const String file = path_get_file(p_path);
	for (const String &part : str_split(p_filter_list, ",", false)) {
		const String filter = str_strip(part);
		if (filter.empty()) {
			continue;
		}
		if (_wildcard(filter.c_str(), p_path.c_str()) || _wildcard(filter.c_str(), file.c_str())) {
			return true;
		}
	}
	return false;
}

bool EditorExport::export_preset(const String &p_project_dir, const ExportPreset &p_preset, String &r_message) {
	std::error_code ec;
	const fs::path project_dir = fs::u8path(p_project_dir);
	if (str_strip(p_preset.export_path).empty()) {
		r_message = "Indiquez le chemin du fichier à produire.";
		return false;
	}
	fs::path target = fs::u8path(str_strip(p_preset.export_path));
	if (target.is_relative()) {
		target = project_dir / target;
	}
	target = target.lexically_normal();
	const bool macos = p_preset.platform == PLATFORM_MACOS;
	const bool windows = p_preset.platform == PLATFORM_WINDOWS;
	if (windows && target.extension() != ".exe") {
		target += ".exe";
	}
	if (macos && target.extension() != ".app") {
		target += ".app";
	}
	const bool web = p_preset.platform == PLATFORM_WEB;
	if (web && target.extension() != ".html" && target.extension() != ".htm") {
		target += ".html";
	}
	const bool android = p_preset.platform == PLATFORM_ANDROID;
	if (android && target.extension() != ".apk") {
		target += ".apk";
	}
	// Identité du jeu exporté : champs du préréglage, sinon paramètres du projet.
	const String app_name = get_effective_name(p_preset);
	const String app_version = get_effective_version(p_preset);
	const String icon_path = get_effective_icon(p_project_dir, p_preset);
	const String company = str_strip(p_preset.company).empty() ? GLOBAL_GET("application/company").as_string() : str_strip(p_preset.company);
	const String copyright = str_strip(p_preset.copyright).empty() ? GLOBAL_GET("application/copyright").as_string() : str_strip(p_preset.copyright);
	ExportTools::Image icon_image;
	String identity_note;
	if (!icon_path.empty() && !ExportTools::load_image(icon_path, icon_image)) {
		identity_note += "\n  À savoir : l'icône n'a pas pu être lue (image PNG ou JPEG attendue) : " + icon_path + ". L'icône de MEX est gardée.";
	}
	const fs::path out_dir = target.parent_path();
	if (out_dir.empty() || fs::equivalent(out_dir, project_dir, ec)) {
		r_message = "Choisissez un autre dossier que celui du projet (un sous-dossier convient).";
		return false;
	}

	const String template_path = p_preset.custom_template.empty() ? find_template(p_preset.platform) : p_preset.custom_template;
	if (!template_path.empty() && !p_preset.custom_template.empty() && fs::is_regular_file(fs::u8path(template_path), ec)) {
		String reason;
		if (!check_template_version(p_preset.platform, template_path, reason)) {
			r_message = "Le modèle personnalisé ne convient pas (" + reason + ") :\n  " + template_path + "\nVidez le champ « Modèle personnalisé » ou indiquez le modèle de MEX " MEX_VERSION ".";
			return false;
		}
	}
	if (template_path.empty() && !get_rejected_templates(p_preset.platform).empty()) {
		r_message = "Aucun modèle d'export de MEX " MEX_VERSION " pour " + p_preset.platform + ". Modèles trouvés mais écartés :\n" + get_rejected_templates(p_preset.platform) + "Installez le paquet de modèles de cette version (Projet > Modèles d'exportation), ou remplacez ces fichiers.";
		return false;
	}
	if (template_path.empty() || !fs::is_regular_file(fs::u8path(template_path), ec)) {
		r_message = "Modèle d'export introuvable pour " + p_preset.platform + ". Placez l'exécutable « " + _template_name(p_preset.platform) + " » de ce système ici :\n  " + get_template_hint(p_preset.platform) + "\nou indiquez son chemin dans « Modèle personnalisé ».\nLe plus simple : installez le paquet de modèles de cette version (Projet > Modèles d'exportation..., ou mex --installer-modeles <paquet.tpz>).";
		return false;
	}
	ec.clear();
	fs::create_directories(out_dir, ec);
	if (ec) {
		r_message = "Impossible de créer le dossier : " + _generic(out_dir);
		return false;
	}

	// Fichiers du projet. Écartés d'office : fichiers et dossiers cachés, archives .pck,
	// export_presets.cfg, le dossier d'export « export/ » et celui du préréglage, et les
	// dossiers qui contiennent un fichier « .mexignore » (l'équivalent du .gdignore de Godot).
	// Le filtre d'inclusion repêche un fichier écarté ; le filtre d'exclusion a le dernier mot.
	std::vector<std::pair<String, String>> files;
	uint64_t total_size = 0;
	const fs::path default_export_dir = project_dir / "export";
	for (fs::recursive_directory_iterator it(project_dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
		const fs::path &path = it->path();
		const String name = path.filename().u8string();
		std::error_code ec2;
		if (it->is_directory(ec2)) {
			if (fs::equivalent(path, out_dir, ec2) || fs::equivalent(path, default_export_dir, ec2) || fs::exists(path / ".mexignore", ec2)) {
				it.disable_recursion_pending();
			}
			continue;
		}
		if (!it->is_regular_file(ec2)) {
			continue;
		}
		const String relative = _generic(fs::relative(path, project_dir, ec2));
		const String ext = path_get_extension(name);
		bool keep = !(relative[0] == '.' || relative.find("/.") != String::npos || ext == "pck" || name == PRESETS_FILE);
		if (!keep && name != PRESETS_FILE && name != ".mexignore" && match_filter(relative, p_preset.include_filter)) {
			keep = true;
		}
		if (keep && match_filter(relative, p_preset.exclude_filter) && name != ProjectSettings::PROJECT_FILE) {
			keep = false;
		}
		if (keep) {
			files.push_back({ relative, _generic(path) });
			total_size += (uint64_t)it->file_size(ec2);
		}
	}
	std::sort(files.begin(), files.end());

	// Nom ou version propres à ce préréglage : le jeu exporté reçoit une copie du fichier de
	// projet où ils sont inscrits (titre de la fenêtre, dossier des sauvegardes...).
	TemporaryFile project_copy;
	if (app_name != GLOBAL_GET("application/name").as_string() || app_version != GLOBAL_GET("application/version").as_string()) {
		for (std::pair<String, String> &file : files) {
			if (file.first != ProjectSettings::PROJECT_FILE) {
				continue;
			}
			ConfigFile project;
			if (project.load(file.second) != OK) {
				break;
			}
			project.set_value("application", "name", Variant(app_name));
			project.set_value("application", "version", Variant(app_version));
			project_copy.path = out_dir / fs::u8path(".mex-projet-" + _file_name(target.stem().u8string()) + ".tmp");
			if (project.save(_generic(project_copy.path)) == OK) {
				file.second = _generic(project_copy.path);
			} else {
				project_copy.path.clear();
			}
			break;
		}
	}

	// Scripts Lua, JavaScript, Python, C# : le jeu exporté lance, comme l'éditeur, les outils
	// installés sur l'ordinateur ; ils ne sont pas dans le jeu. L'export le rappelle.
	String tools_note;
	{
		bool used[Pont::LANG_MAX] = {};
		for (const std::pair<String, String> &file : files) {
			const int language = Pont::find_language(file.first);
			if (language >= 0) {
				used[language] = true;
			}
		}
		String names, needs;
		for (int i = 0; i < Pont::LANG_MAX; i++) {
			if (!used[i]) {
				continue;
			}
			names += (names.empty() ? "" : ", ") + String(Pont::get_language_info((Pont::Language)i).name);
			String need;
			switch (i) {
				case Pont::LANG_LUA: need = "Lua"; break;
				case Pont::LANG_JAVASCRIPT: need = "Node.js"; break;
				case Pont::LANG_PYTHON: need = "Python 3"; break;
				default: need = windows ? "" : "Mono (mcs et mono)"; break; // C# : Windows fournit le .NET Framework
			}
			if (!need.empty()) {
				needs += (needs.empty() ? "" : ", ") + need;
			}
		}
		if (!names.empty() && web) {
			tools_note = "\n  ATTENTION : ce projet contient des scripts " + names + ". Un jeu dans un navigateur ne peut pas lancer ces outils : ces scripts ne s'exécuteront pas. Seul MexScript (.mx) fonctionne sur le web.";
		} else if (!names.empty() && !needs.empty()) {
			tools_note = "\n  À savoir : ce projet contient des scripts " + names + ". L'ordinateur du joueur doit avoir : " + needs + ". Sans cela, ces scripts ne s'exécutent pas (le jeu l'écrit dans son journal).";
		} else if (!names.empty()) {
			tools_note = "\n  À savoir : les scripts C# sont compilés au lancement du jeu par le .NET Framework fourni avec Windows ; rien à installer.";
		}
	}

	if (android) {
		// Android : le modèle « mex-jeu.apk » reçoit l'archive du jeu, son nom, sa version et
		// son icône, puis il est signé. Aucun outil Android n'est nécessaire.
		ExportTools::AndroidOptions options;
		options.package = str_strip(p_preset.bundle_identifier);
		options.label = app_name;
		options.version_name = app_version;
		options.version_code = std::max(1, p_preset.version_code);
		options.icon = icon_image;
		String key_note;
		String reason;
		const String keystore = str_strip(p_preset.keystore);
		if (keystore.empty()) {
			if (!ExportTools::load_debug_key(options.key, reason)) {
				r_message = "Clé de mise au point illisible : " + reason;
				return false;
			}
			key_note = "signé avec la clé de mise au point de MEX (pour essayer et partager le jeu ; pour le publier, créez votre clé)";
		} else {
			const String key_path = fs::u8path(keystore).is_relative() ? path_join(p_project_dir, keystore) : keystore;
			Error err = OK;
			const String pem = FileAccess::get_file_as_string(key_path, &err);
			if (err != OK || pem.empty()) {
				r_message = "Fichier de clé illisible : " + key_path;
				return false;
			}
			if (!ExportTools::load_signing_key(pem, pem, options.key, reason)) {
				r_message = "Fichier de clé refusé (" + key_path + ") : " + reason;
				return false;
			}
			key_note = "signé avec votre clé (" + path_get_file(key_path) + ")";
		}
		TemporaryFile pack;
		pack.path = out_dir / fs::u8path(".mex-jeu-" + _file_name(target.stem().u8string()) + ".pck.tmp");
		if (PackedData::create(_generic(pack.path), files, false) != OK) {
			r_message = "Échec de l'écriture de l'archive : " + _generic(pack.path);
			return false;
		}
		if (!ExportTools::build_apk(template_path, _generic(target), _generic(pack.path), options, reason)) {
			r_message = reason;
			return false;
		}
		const uintmax_t apk_size = fs::file_size(target, ec);
		r_message = "« " + p_preset.name + " » exporté : " + _generic(target);
		r_message += "\n  paquet Android « " + options.package + " », version " + app_version + " (numéro " + itos(options.version_code) + "), " + itos((int64_t)files.size()) + " fichiers, " + itos((int64_t)((ec ? 0 : apk_size) / 1024 + 1)) + " Ko ; " + key_note + ".";
		r_message += "\n  Copiez le fichier .apk sur le téléphone et ouvrez-le pour l'installer (Android 7.0 ou plus récent ; autorisez l'installation depuis cette source).";
		if (!tools_note.empty()) {
			r_message += "\n  ATTENTION : ce projet contient des scripts d'autres langages (Lua, JavaScript, Python, C#). Android ne peut pas lancer ces outils : seuls les scripts MexScript (.mx) fonctionnent.";
		}
		r_message += identity_note;
		return true;
	}

	if (web) {
		// Web : une page HTML, le moteur (JavaScript et WebAssembly réunis dans « mex-jeu.js »)
		// et l'archive du jeu. « Tout réunir dans la page » donne un seul fichier .html.
		const String stem = _file_name(target.stem().u8string());
		const fs::path pack_path = out_dir / fs::u8path(stem + ".pck");
		const fs::path engine_path = out_dir / fs::u8path(stem + ".js");
		if (PackedData::create(_generic(pack_path), files, false) != OK) {
			r_message = "Échec de l'écriture de l'archive : " + _generic(pack_path);
			return false;
		}
		String loading;
		if (p_preset.embed_pck) {
			Error err = OK;
			const std::vector<uint8_t> pack = FileAccess::get_file_as_bytes(_generic(pack_path), &err);
			String engine = FileAccess::get_file_as_string(template_path, &err);
			if (err != OK || pack.empty() || engine.empty()) {
				r_message = "Impossible de relire l'archive ou le modèle : " + template_path;
				return false;
			}
			// Le moteur est recopié dans la page : aucune balise ne doit s'y fermer par accident.
			engine = str_replace(str_replace(engine, "</script", "<\\/script"), "<!--", "<\\!--");
			loading = "<script id=\"archive\" type=\"application/base64\">" + _base64(pack) + "</script>\n<script>MEX.incorporee(\"archive\");</script>\n<script>\n" + engine + "\n</script>";
			fs::remove(pack_path, ec);
			fs::remove(engine_path, ec);
		} else {
			if (FileAccess::copy(template_path, _generic(engine_path)) != OK) {
				r_message = "Impossible de copier le moteur vers : " + _generic(engine_path);
				return false;
			}
			loading = "<script>MEX.demarrer({ archive: \"" + stem + ".pck\", moteur: \"" + stem + ".js\" });</script>";
		}
		// Icône de l'onglet : l'icône du projet si c'est une image PNG.
		String icon_tag = "<link rel=\"icon\" href=\"data:,\">\n"; // pas d'icône : aucune demande de favicon.ico
		if (!icon_image.empty()) {
			icon_tag = "<link rel=\"icon\" type=\"image/png\" href=\"data:image/png;base64," + _base64(ExportTools::encode_png(ExportTools::fit_square(icon_image, 64))) + "\">\n";
		}
		String game_name = app_name;
		if (game_name.empty()) {
			game_name = stem;
		}
		String page = get_web_shell();
		page = str_replace(page, "@TITRE@", _xml(game_name));
		page = str_replace(page, "@LARGEUR@", itos(std::max<int64_t>(1, GLOBAL_GET("display/width").as_int())));
		page = str_replace(page, "@HAUTEUR@", itos(std::max<int64_t>(1, GLOBAL_GET("display/height").as_int())));
		page = str_replace(page, "@ICONE@", icon_tag);
		page = str_replace(page, "@CHARGEMENT@", loading);
		if (FileAccess::write_string(_generic(target), page) != OK) {
			r_message = "Impossible d'écrire : " + _generic(target);
			return false;
		}
		const String size_text = itos((int64_t)files.size()) + " fichiers, " + itos((int64_t)((total_size + 1023) / 1024)) + " Ko";
		r_message = "« " + p_preset.name + " » exporté : " + _generic(target);
		if (p_preset.embed_pck) {
			r_message += "\n  un seul fichier : la page contient le moteur et le jeu (" + size_text + "). Elle s'ouvre d'un double-clic.";
		} else {
			r_message += "\n  " + stem + ".js et " + stem + ".pck à côté de la page (" + size_text + "). À placer sur un serveur web : la page ne s'ouvre pas d'un double-clic.";
		}
		r_message += tools_note + identity_note;
		return true;
	}

	String exe_name = target.stem().u8string();
	fs::path exe_path = target;
	fs::path pack_dir = out_dir;
	if (macos) {
		// Paquet d'application : Jeu.app/Contents/{Info.plist, MacOS/<exécutable>, Resources/<archive>}.
		exe_name = _file_name(exe_name);
		ec.clear();
		fs::remove_all(target, ec);
		fs::create_directories(target / "Contents" / "MacOS", ec);
		fs::create_directories(target / "Contents" / "Resources", ec);
		if (ec) {
			r_message = "Impossible de créer le paquet : " + _generic(target);
			return false;
		}
		exe_path = target / "Contents" / "MacOS" / fs::u8path(exe_name);
		pack_dir = target / "Contents" / "Resources";
	}
	if (FileAccess::copy(template_path, _generic(exe_path)) != OK) {
		r_message = "Impossible de copier l'exécutable vers : " + _generic(exe_path);
		return false;
	}
	_make_executable(exe_path);

	if (windows) {
		// Icône et informations de version (Explorateur, barre des tâches, propriétés du fichier) :
		// inscrites dans l'exécutable avant que l'archive du jeu n'y soit ajoutée.
		ExportTools::WindowsInfo info;
		if (!icon_image.empty()) {
			info.icon = ExportTools::make_ico(icon_image);
		}
		info.file_version = app_version;
		info.product_name = app_name;
		info.file_description = str_strip(p_preset.description).empty() ? app_name : str_strip(p_preset.description);
		info.company = company;
		info.copyright = copyright;
		info.original_filename = exe_path.filename().u8string();
		String reason;
		if (!ExportTools::set_windows_resources(_generic(exe_path), info, reason)) {
			identity_note += "\n  À savoir : l'icône et la version n'ont pas pu être inscrites dans l'exécutable (" + reason + ") ; il garde celles de MEX.";
		}
	} else if (!macos && !icon_image.empty()) {
		// Linux : un exécutable ne porte pas d'icône ; l'image est posée à côté (lanceurs, raccourcis).
		FileAccess::write_bytes(_generic(out_dir / fs::u8path(exe_name + ".png")), ExportTools::encode_png(ExportTools::fit_square(icon_image, 256)));
	}

	const bool embed = p_preset.embed_pck && !macos; // macOS : une signature ne survit pas à un ajout
	const fs::path pack_path = embed ? exe_path : pack_dir / fs::u8path(exe_name + ".pck");
	if (PackedData::create(_generic(pack_path), files, embed) != OK) {
		r_message = "Échec de l'écriture de l'archive : " + _generic(pack_path);
		return false;
	}

	int libraries = 0;
	if (!macos) {
		// Bibliothèques placées à côté du modèle (SDL2.dll quand SDL n'est pas liée statiquement).
		for (fs::directory_iterator it(fs::u8path(template_path).parent_path(), ec), end; !ec && it != end; it.increment(ec)) {
			if (path_get_extension(it->path().filename().u8string()) == "dll" && windows) {
				if (FileAccess::copy(_generic(it->path()), _generic(out_dir / it->path().filename())) == OK) {
					libraries++;
				}
			}
		}
	} else {
		const String game_name = app_name;
		const String identifier = p_preset.bundle_identifier.empty() ? String("com.exemple.jeu") : p_preset.bundle_identifier;
		// Icône : celle du préréglage ou du projet (image convertie), sinon icon.icns à la racine
		// du projet, sinon celle de MEX livrée avec l'éditeur.
		bool has_icon = !icon_image.empty() && FileAccess::write_bytes(_generic(pack_dir / "icon.icns"), ExportTools::make_icns(icon_image)) == OK;
		const String editor_dir = path_get_base_dir(OS::get_singleton()->get_executable_path());
		for (const String &icon : { path_join(p_project_dir, "icon.icns"), path_join(editor_dir, "branding/mex.icns"), path_join(editor_dir, "mex.icns") }) {
			if (!has_icon && FileAccess::exists(icon) && FileAccess::copy(icon, _generic(pack_dir / "icon.icns")) == OK) {
				has_icon = true;
				break;
			}
		}
		std::ofstream plist(target / "Contents" / "Info.plist", std::ios::binary | std::ios::trunc);
		plist << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
			  << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
			  << "<plist version=\"1.0\">\n<dict>\n"
			  << "\t<key>CFBundleExecutable</key>\n\t<string>" << _xml(exe_name) << "</string>\n"
			  << "\t<key>CFBundleIdentifier</key>\n\t<string>" << _xml(identifier) << "</string>\n"
			  << "\t<key>CFBundleName</key>\n\t<string>" << _xml(game_name) << "</string>\n"
			  << "\t<key>CFBundleDisplayName</key>\n\t<string>" << _xml(game_name) << "</string>\n"
			  << "\t<key>CFBundlePackageType</key>\n\t<string>APPL</string>\n"
			  << "\t<key>CFBundleInfoDictionaryVersion</key>\n\t<string>6.0</string>\n"
			  << "\t<key>CFBundleShortVersionString</key>\n\t<string>" << _xml(app_version) << "</string>\n"
			  << "\t<key>CFBundleVersion</key>\n\t<string>" << _xml(app_version) << "</string>\n";
		if (!copyright.empty()) {
			plist << "\t<key>NSHumanReadableCopyright</key>\n\t<string>" << _xml(copyright) << "</string>\n";
		}
		if (has_icon) {
			plist << "\t<key>CFBundleIconFile</key>\n\t<string>icon.icns</string>\n";
		}
		plist << "\t<key>LSMinimumSystemVersion</key>\n\t<string>10.13</string>\n"
			  << "\t<key>NSHighResolutionCapable</key>\n\t<true/>\n"
			  << "</dict>\n</plist>\n";
		if (!plist.good()) {
			r_message = "Impossible d'écrire Info.plist dans : " + _generic(target);
			return false;
		}
	}

	const String size_text = itos((int64_t)files.size()) + " fichiers, " + itos((int64_t)((total_size + 1023) / 1024)) + " Ko";
	r_message = "« " + p_preset.name + " » exporté : " + _generic(target);
	if (macos) {
		r_message += "\n  paquet d'application, archive dans Contents/Resources (" + size_text + ")";
	} else if (embed) {
		r_message += "\n  un seul fichier, archive incorporée (" + size_text + ")";
	} else {
		r_message += "\n  " + exe_name + ".pck à côté de l'exécutable (" + size_text + ")";
	}
	if (libraries > 0) {
		r_message += "\n  " + itos(libraries) + " bibliothèque(s)";
	}
	r_message += tools_note + identity_note;
	return true;
}
