// Pont vers les langages installés sur l'ordinateur (voir pont.h).
#include "pont.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/io/pack.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "core/os/process.h"
#include "core/string/ustring.h"
#include "modules/mexscript/mexscript.h"

#include <SDL.h>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>

namespace {

using namespace Pont;

const LanguageInfo LANGUAGES[LANG_MAX] = {
	{ "Lua", "lua", "lua", "Lua", "https://www.lua.org (sous Windows : « winget install DEVCOM.Lua » ou LuaForWindows)" },
	{ "JavaScript", "js", "node", "Node.js", "https://nodejs.org" },
	{ "Python", "py", "python", "Python 3", "https://www.python.org (cochez « Add python.exe to PATH » pendant l'installation)" },
#ifdef _WIN32
	{ "C#", "cs", "csc", "le compilateur C# (csc.exe du .NET Framework)", "il est fourni avec Windows : dossier Windows\\Microsoft.NET\\Framework64\\v4.0.30319" },
#else
	{ "C#", "cs", "csc", "Mono (mcs et mono)", "https://www.mono-project.com (Debian, Ubuntu : paquet mono-mcs)" },
#endif
};
const char *HELPER_FILES[LANG_MAX] = { "pont.lua", "pont.js", "pont.py", "Pont.cs" };

// --- Valeurs <-> JSON -------------------------------------------------------------------
// Les types que JSON ne connaît pas voyagent dans un objet à une seule clé :
// {"_v2":[x,y]} {"_v3":[x,y,z]} {"_c":[r,v,b,a]} {"_r2":[x,y,l,h]} {"_o":[identifiant,
// classe, script]} {"_f":[identifiant, méthode]} {"_s":[identifiant, signal]} {"_k":classe}.

void _encode_number(double p_value, bool p_single, String &r_out) {
	if (!std::isfinite(p_value)) {
		r_out += "0.0";
		return;
	}
	char buffer[40];
	if (p_single) {
		snprintf(buffer, sizeof(buffer), "%.9g", p_value);
	} else {
		snprintf(buffer, sizeof(buffer), "%.15g", p_value);
		if (strtod(buffer, nullptr) != p_value) {
			snprintf(buffer, sizeof(buffer), "%.17g", p_value);
		}
	}
	r_out += buffer;
	if (!strpbrk(buffer, ".eE")) {
		r_out += ".0"; // reste un nombre à virgule pour Lua, Python et C#
	}
}

void _encode_string(const String &p_text, String &r_out) {
	r_out += '"';
	for (const char c : p_text) {
		switch (c) {
			case '"':
				r_out += "\\\"";
				break;
			case '\\':
				r_out += "\\\\";
				break;
			case '\n':
				r_out += "\\n";
				break;
			case '\r':
				r_out += "\\r";
				break;
			case '\t':
				r_out += "\\t";
				break;
			default:
				if ((unsigned char)c < 0x20) {
					char buffer[8];
					snprintf(buffer, sizeof(buffer), "\\u%04x", (unsigned)(unsigned char)c);
					r_out += buffer;
				} else {
					r_out += c;
				}
		}
	}
	r_out += '"';
}

void _encode_object(const Object *p_object, String &r_out) {
	if (!p_object) {
		r_out += "null";
		return;
	}
	r_out += "{\"_o\":[";
	r_out += itos((int64_t)p_object->get_instance_id());
	r_out += ',';
	_encode_string(p_object->get_class(), r_out);
	r_out += ',';
	String script_path;
	if (Script *script = Object::cast_to<Script>(p_object->get_script().as_object())) {
		if (PontScript *pont = Object::cast_to<PontScript>(script)) {
			script_path = pont->get_script_path();
		} else {
			script_path = script->get_path();
		}
		if (script_path.empty()) {
			script_path = "script-" + itos((int64_t)script->get_instance_id());
		}
	}
	_encode_string(script_path, r_out);
	r_out += "]}";
}

void _encode(const Variant &p_value, String &r_out, int p_depth = 0) {
	if (p_depth > 32) {
		r_out += "null";
		return;
	}
	switch (p_value.get_type()) {
		case Variant::NIL:
			r_out += "null";
			break;
		case Variant::BOOL:
			r_out += p_value.as_bool() ? "true" : "false";
			break;
		case Variant::INT:
			r_out += itos(p_value.as_int());
			break;
		case Variant::FLOAT:
			_encode_number(p_value.as_float(), false, r_out);
			break;
		case Variant::STRING:
			_encode_string(p_value.as_string(), r_out);
			break;
		case Variant::VECTOR2: {
			const Vector2 v = p_value.as_vector2();
			r_out += "{\"_v2\":[";
			_encode_number(v.x, true, r_out);
			r_out += ',';
			_encode_number(v.y, true, r_out);
			r_out += "]}";
		} break;
		case Variant::VECTOR3: {
			const Vector3 v = p_value.as_vector3();
			r_out += "{\"_v3\":[";
			_encode_number(v.x, true, r_out);
			r_out += ',';
			_encode_number(v.y, true, r_out);
			r_out += ',';
			_encode_number(v.z, true, r_out);
			r_out += "]}";
		} break;
		case Variant::RECT2: {
			const Rect2 r = p_value.as_rect2();
			r_out += "{\"_r2\":[";
			_encode_number(r.position.x, true, r_out);
			r_out += ',';
			_encode_number(r.position.y, true, r_out);
			r_out += ',';
			_encode_number(r.size.x, true, r_out);
			r_out += ',';
			_encode_number(r.size.y, true, r_out);
			r_out += "]}";
		} break;
		case Variant::COLOR: {
			const Color c = p_value.as_color();
			r_out += "{\"_c\":[";
			_encode_number(c.r, true, r_out);
			r_out += ',';
			_encode_number(c.g, true, r_out);
			r_out += ',';
			_encode_number(c.b, true, r_out);
			r_out += ',';
			_encode_number(c.a, true, r_out);
			r_out += "]}";
		} break;
		case Variant::OBJECT:
			_encode_object(p_value.as_object(), r_out);
			break;
		case Variant::ARRAY: {
			const Array array = p_value.as_array();
			r_out += '[';
			for (int i = 0; i < array.size(); i++) {
				if (i) {
					r_out += ',';
				}
				_encode(array[i], r_out, p_depth + 1);
			}
			r_out += ']';
		} break;
		case Variant::DICTIONARY: {
			const Dictionary dictionary = p_value.as_dictionary();
			r_out += '{';
			bool first = true;
			for (const auto &entry : dictionary.map()) {
				if (!first) {
					r_out += ',';
				}
				first = false;
				_encode_string(entry.first.as_string(), r_out);
				r_out += ':';
				_encode(entry.second, r_out, p_depth + 1);
			}
			r_out += '}';
		} break;
		case Variant::CALLABLE: {
			const Callable callable = p_value.as_callable();
			if (callable.object_id == 0) {
				r_out += "null"; // une fonction anonyme de MexScript ne se transmet pas
			} else {
				r_out += "{\"_f\":[" + itos((int64_t)callable.object_id) + ",";
				_encode_string(callable.method, r_out);
				r_out += "]}";
			}
		} break;
		case Variant::SIGNAL: {
			const Signal signal = p_value.as_signal();
			r_out += "{\"_s\":[" + itos((int64_t)signal.object_id) + ",";
			_encode_string(signal.name, r_out);
			r_out += "]}";
		} break;
		default:
			r_out += "null";
	}
}

Variant _decode(const Variant &p_json, int p_depth = 0) {
	if (p_depth > 32) {
		return Variant();
	}
	if (p_json.get_type() == Variant::ARRAY) {
		const Array source = p_json.as_array();
		Array result;
		for (int i = 0; i < source.size(); i++) {
			result.push_back(_decode(source[i], p_depth + 1));
		}
		return result;
	}
	if (p_json.get_type() != Variant::DICTIONARY) {
		return p_json;
	}
	const Dictionary source = p_json.as_dictionary();
	if (source.size() == 1) {
		const String key = source.map().begin()->first.as_string();
		const Variant &value = source.map().begin()->second;
		if (key.size() >= 2 && key[0] == '_' && value.get_type() == Variant::ARRAY) {
			const Array a = value.as_array();
			auto number = [&a](int p_index) { return p_index < a.size() ? a[p_index].as_float() : 0.0; };
			if (key == "_v2") {
				return Vector2((real_t)number(0), (real_t)number(1));
			}
			if (key == "_v3") {
				return Vector3((real_t)number(0), (real_t)number(1), (real_t)number(2));
			}
			if (key == "_c") {
				return Color((float)number(0), (float)number(1), (float)number(2), a.size() > 3 ? (float)number(3) : 1.0f);
			}
			if (key == "_r2") {
				return Rect2((real_t)number(0), (real_t)number(1), (real_t)number(2), (real_t)number(3));
			}
			if (key == "_o") {
				Object *object = a.size() > 0 ? ObjectDB::get_instance((ObjectID)a[0].as_int()) : nullptr;
				return object ? Variant(object) : Variant();
			}
			if (key == "_f" && a.size() >= 2) {
				Object *object = ObjectDB::get_instance((ObjectID)a[0].as_int());
				return object ? Variant(Callable(object, a[1].as_string())) : Variant();
			}
			if (key == "_s" && a.size() >= 2) {
				Object *object = ObjectDB::get_instance((ObjectID)a[0].as_int());
				return object ? Variant(Signal(object, a[1].as_string())) : Variant();
			}
		}
	}
	Dictionary result;
	for (const auto &entry : source.map()) {
		result[entry.first] = _decode(entry.second, p_depth + 1);
	}
	return result;
}

// --- Dossier de travail et outils -------------------------------------------------------
String work_dir;

String _hash_text(const String &p_text) {
	uint64_t hash = 1469598103934665603ULL;
	for (const char c : p_text) {
		hash = (hash ^ (unsigned char)c) * 1099511628211ULL;
	}
	char buffer[20];
	snprintf(buffer, sizeof(buffer), "%016llx", (unsigned long long)hash);
	return buffer;
}

// Écrit sur le disque le fichier d'aide incorporé (seulement s'il manque ou diffère).
String _helper_path(Language p_language) {
	const String name = HELPER_FILES[p_language];
	const String path = path_join(get_work_dir(), name);
	for (const PontAide *aide = PONT_AIDES; aide->name; aide++) {
		if (name == aide->name) {
			const String content((const char *)aide->data, aide->size);
			if (!FileAccess::exists(path) || FileAccess::get_file_as_string(path) != content) {
				FileAccess::make_dir_recursive(get_work_dir());
				FileAccess::write_string(path, content);
			}
			return path;
		}
	}
	return String();
}

String _helper_source(Language p_language) {
	const String name = HELPER_FILES[p_language];
	for (const PontAide *aide = PONT_AIDES; aide->name; aide++) {
		if (name == aide->name) {
			return String((const char *)aide->data, aide->size);
		}
	}
	return String();
}

std::map<String, String> tool_settings;
bool tool_settings_loaded = false;

String _settings_file() {
	String folder;
	if (char *pref = SDL_GetPrefPath("Metoushela", "MEX")) {
		folder = pref;
		SDL_free(pref);
	}
	return folder.empty() ? String() : folder + "outils.cfg";
}

void _load_tool_settings() {
	if (tool_settings_loaded) {
		return;
	}
	tool_settings_loaded = true;
	const String file = _settings_file();
	if (file.empty() || !FileAccess::exists(file)) {
		return;
	}
	for (const String &line : str_split(FileAccess::get_file_as_string(file), "\n", false)) {
		const size_t equal = line.find('=');
		if (equal == String::npos || line[0] == '#') {
			continue;
		}
		tool_settings[str_strip(line.substr(0, equal))] = str_strip(line.substr(equal + 1));
	}
}

String _tool_choice(const String &p_key) {
	const String variable = "MEX_" + str_to_upper(p_key);
	if (const char *value = getenv(variable.c_str())) {
		if (*value) {
			return value;
		}
	}
	return get_tool_setting(p_key);
}

bool _run_quietly(const String &p_program, const std::vector<String> &p_arguments, String &r_output) {
	String errors;
	int code = -1;
	r_output.clear();
	if (!Process::run(p_program, p_arguments, String(), &r_output, &errors, &code)) {
		return false;
	}
	if (r_output.empty()) {
		r_output = errors;
	}
	return code == 0;
}

String _first_line(const String &p_text) {
	const size_t end = p_text.find_first_of("\r\n");
	return str_strip(end == String::npos ? p_text : p_text.substr(0, end));
}

#ifdef _WIN32
// Emplacements habituels sous Windows quand le programme n'est pas dans le PATH.
void _add_windows_candidates(Language p_language, std::vector<String> &r_candidates) {
	std::error_code ec;
	auto env = [](const char *p_name) { const char *value = getenv(p_name); return String(value ? value : ""); };
	auto add_matching = [&](const String &p_folder, const String &p_prefix, const String &p_file) {
		if (p_folder.empty() || !std::filesystem::is_directory(std::filesystem::u8path(p_folder), ec)) {
			return;
		}
		std::vector<String> found;
		for (const auto &entry : std::filesystem::directory_iterator(std::filesystem::u8path(p_folder), ec)) {
			const String name = entry.path().filename().u8string();
			if (str_begins_with(str_to_lower(name), str_to_lower(p_prefix))) {
				found.push_back(path_join(path_join(p_folder, name), p_file));
			}
		}
		std::sort(found.rbegin(), found.rend()); // la version la plus récente d'abord
		for (const String &path : found) {
			r_candidates.push_back(path);
		}
	};
	switch (p_language) {
		case LANG_LUA:
			add_matching(env("ProgramFiles"), "Lua", "lua.exe");
			add_matching(env("ProgramFiles(x86)"), "Lua", "lua.exe");
			break;
		case LANG_JAVASCRIPT:
			r_candidates.push_back(path_join(env("ProgramFiles"), "nodejs\\node.exe"));
			break;
		case LANG_PYTHON:
			add_matching(path_join(env("LOCALAPPDATA"), "Programs\\Python"), "Python3", "python.exe");
			add_matching(env("ProgramFiles"), "Python3", "python.exe");
			break;
		case LANG_CSHARP:
			r_candidates.push_back(path_join(env("WINDIR"), "Microsoft.NET\\Framework64\\v4.0.30319\\csc.exe"));
			r_candidates.push_back(path_join(env("WINDIR"), "Microsoft.NET\\Framework\\v4.0.30319\\csc.exe"));
			break;
		default:
			break;
	}
	for (String &candidate : r_candidates) {
		candidate = str_replace(candidate, "/", "\\"); // chemins de Windows, pour l'affichage
	}
}
#endif

Tool tools[LANG_MAX];
bool tools_searched[LANG_MAX] = {};

void _search_tool(Language p_language, Tool &r_tool) {
	r_tool = Tool();
	const LanguageInfo &info = LANGUAGES[p_language];
#ifdef __EMSCRIPTEN__
	r_tool.problem = String("Un jeu dans un navigateur ne peut pas lancer ") + info.tool_name + ".";
	return;
#else
	std::vector<String> candidates;
	const String choice = _tool_choice(info.tool_key);
	if (!choice.empty()) {
		candidates.push_back(choice);
	} else {
		switch (p_language) {
			case LANG_LUA:
				candidates = { "lua", "lua5.4", "lua54", "lua5.3", "lua53", "luajit", "lua5.2", "lua52", "lua5.1", "lua51" };
				break;
			case LANG_JAVASCRIPT:
				candidates = { "node", "nodejs" };
				break;
			case LANG_PYTHON:
#ifdef _WIN32
				candidates = { "python", "py", "python3" };
#else
				candidates = { "python3", "python" };
#endif
				break;
			case LANG_CSHARP:
#ifdef _WIN32
				candidates = { "csc" };
#else
				candidates = { "mcs" };
#endif
				break;
			default:
				break;
		}
#ifdef _WIN32
		_add_windows_candidates(p_language, candidates);
#endif
	}
	String output;
	if (p_language == LANG_CSHARP) {
		for (const String &candidate : candidates) {
#ifdef _WIN32
			const bool ok = _run_quietly(candidate, { "/nologo", "/help" }, output);
			const String version = "csc (.NET Framework)";
#else
			const bool ok = _run_quietly(candidate, { "--version" }, output);
			const String version = _first_line(output);
#endif
			if (ok) {
				r_tool.compiler = candidate;
				r_tool.version = version;
				break;
			}
		}
		if (r_tool.compiler.empty()) {
			r_tool.problem = choice.empty() ? String("introuvable") : "« " + choice + " » ne se lance pas";
			return;
		}
#ifndef _WIN32
		// Hors de Windows, le programme compilé est lancé par Mono.
		const String mono_choice = _tool_choice("mono");
		const String mono = mono_choice.empty() ? String("mono") : mono_choice;
		if (!_run_quietly(mono, { "--version" }, output)) {
			r_tool.problem = "le compilateur est là, mais « " + mono + " » (qui lance les programmes C#) est introuvable";
			return;
		}
		r_tool.program = mono;
#endif
		r_tool.found = true;
		return;
	}
	const String helper = _helper_path(p_language);
	for (const String &candidate : candidates) {
		// Le fichier d'aide dit lui-même sa version : on sait ainsi que l'outil le fait tourner
		// (sous Windows, « python » peut n'être qu'un raccourci vers le Microsoft Store).
		if (_run_quietly(candidate, { helper, "--version" }, output) && str_begins_with(output, "mex-pont ")) {
			r_tool.found = true;
			r_tool.program = candidate;
			r_tool.version = _first_line(output).substr(9);
			if (!r_tool.version.empty() && (r_tool.version[0] >= 'a' && r_tool.version[0] <= 'z')) {
				const size_t space = r_tool.version.find(' ');
				r_tool.version = space == String::npos ? r_tool.version : r_tool.version.substr(space + 1);
			}
			if (output.find("trop ancien") != String::npos) {
				r_tool.found = false;
				r_tool.problem = _first_line(output).substr(9);
				continue;
			}
			return;
		}
	}
	if (r_tool.problem.empty()) {
		r_tool.problem = choice.empty() ? String("introuvable") : "« " + choice + " » ne se lance pas";
	}
#endif
}

String _missing_tool_message(Language p_language) {
	const LanguageInfo &info = LANGUAGES[p_language];
	return String(info.tool_name) + " n'est pas utilisable sur cet ordinateur (" + get_tool(p_language).problem + "). Les scripts ." + info.extension +
			" ne s'exécutent pas. Installation : " + info.install_hint + ". Vous pouvez aussi indiquer son emplacement dans Aide > Langages de script.";
}

// Numéro de ligne d'un message d'erreur qui cite p_path (« chemin:12: », « chemin(12,5) »,
// « File "chemin", line 12 »). 0 si le message ne le dit pas.
int _find_error_line(const String &p_message, const String &p_path) {
	size_t from = 0;
	while (true) {
		const size_t at = p_message.find(p_path, from);
		if (at == String::npos) {
			return 0;
		}
		size_t i = at + p_path.size();
		if (i < p_message.size() && (p_message[i] == ':' || p_message[i] == '(')) {
			i++;
		} else if (p_message.compare(i, 8, "\", line ") == 0) {
			i += 8;
		} else {
			from = at + 1;
			continue;
		}
		int line = 0;
		while (i < p_message.size() && p_message[i] >= '0' && p_message[i] <= '9') {
			line = line * 10 + (p_message[i] - '0');
			i++;
		}
		if (line > 0) {
			return line;
		}
		from = at + 1;
	}
}

// --- C# : compilation de tous les scripts du projet en un programme ---------------------
void _collect_files(const String &p_dir, const String &p_extension, std::vector<String> &r_files) {
	std::vector<String> files, dirs;
	FileAccess::list_dir(p_dir, &files, &dirs);
	for (const String &file : files) {
		if (path_get_extension(file) == p_extension) {
			r_files.push_back(path_join(p_dir, file));
		}
	}
	for (const String &dir : dirs) {
		if (!dir.empty() && dir[0] != '.') {
			_collect_files(path_join(p_dir, dir), p_extension, r_files);
		}
	}
}

// Jeu exporté : les scripts sont dans l'archive, où « require » et « import » ne savent pas
// chercher. Les fichiers du langage sont copiés une fois dans le dossier de travail, et le
// script est déclaré à cet endroit : un script peut ainsi charger ses voisins comme dans
// l'éditeur. Renvoie le chemin de la copie de p_path ; vide en cas d'échec.
String _extracted_path(Language p_language, const String &p_path) {
	static String extracted[LANG_MAX]; // dossier des copies, par langage
	static String extracted_key[LANG_MAX];
	const String key = ProjectSettings::get_singleton()->get_resource_path() + PackedData::get_pack_path();
	if (extracted_key[p_language] != key) {
		extracted_key[p_language] = key;
		const String extension = LANGUAGES[p_language].extension;
		const String folder = path_join(path_join(path_join(get_work_dir(), extension), _hash_text(key)), "src");
		std::error_code ec;
		std::filesystem::remove_all(std::filesystem::u8path(folder), ec);
		std::vector<String> files;
		_collect_files("res://", extension, files);
		bool ok = true;
		for (const String &file : files) {
			const String target = path_join(folder, file.substr(6)); // sans « res:// »
			FileAccess::make_dir_recursive(path_get_base_dir(target));
			ok = FileAccess::write_string(target, FileAccess::get_file_as_string(file)) == OK && ok;
		}
		extracted[p_language] = ok ? folder : String();
	}
	if (extracted[p_language].empty() || !str_begins_with(p_path, "res://")) {
		return String();
	}
	return path_join(extracted[p_language], p_path.substr(6));
}

struct CSharpBuild {
	String key;
	String program;
	String error;
};
CSharpBuild last_build;

// Compile les .cs du projet (et Pont.cs) ; le résultat est gardé tant que rien ne change.
// p_path / p_source : texte à employer à la place du fichier (script en cours d'édition).
bool _build_csharp(const String &p_path, const String &p_source, String &r_program, String &r_error) {
	const Tool &tool = get_tool(LANG_CSHARP);
	std::vector<String> files;
	_collect_files("res://", "cs", files);
	if (!p_path.empty() && std::find(files.begin(), files.end(), p_path) == files.end()) {
		files.push_back(p_path);
	}
	std::sort(files.begin(), files.end());
	std::vector<String> sources;
	String all = _helper_source(LANG_CSHARP) + tool.compiler;
	for (const String &file : files) {
		sources.push_back(file == p_path && !p_source.empty() ? p_source : FileAccess::get_file_as_string(file));
		all += "\n//" + file + "\n" + sources.back();
	}
	const String key = _hash_text(all);
	const String folder = path_join(path_join(get_work_dir(), "cs"), _hash_text(ProjectSettings::get_singleton()->get_resource_path() + PackedData::get_pack_path()));
	const String program = path_join(folder, "scripts-" + key + ".exe");
	if (last_build.key == key) {
		r_program = last_build.program;
		r_error = last_build.error;
		return r_error.empty();
	}
	last_build.key = key;
	last_build.program = program;
	last_build.error.clear();
	r_program = program;
	r_error.clear();
	if (FileAccess::exists(program)) {
		return true;
	}
	// Une copie des sources dans le dossier de travail : le compilateur ne sait pas lire
	// dans l'archive d'un jeu exporté.
	std::error_code ec;
	std::filesystem::remove_all(std::filesystem::u8path(folder), ec);
	const String source_dir = path_join(folder, "src");
	std::vector<String> arguments = { "-nologo", "-target:exe", "-optimize+", "-debug+", "-nowarn:1591,0649,0169,0414", "-r:Microsoft.CSharp.dll", "-r:System.Core.dll", "-out:" + program, path_join(source_dir, "Pont.cs") };
	FileAccess::make_dir_recursive(source_dir);
	FileAccess::write_string(path_join(source_dir, "Pont.cs"), _helper_source(LANG_CSHARP));
	for (size_t i = 0; i < files.size(); i++) {
		const String target = path_join(source_dir, files[i].substr(6)); // sans « res:// »
		FileAccess::make_dir_recursive(path_get_base_dir(target));
		FileAccess::write_string(target, sources[i]);
		arguments.push_back(target);
	}
	String output, errors;
	int code = -1;
	if (!Process::run(tool.compiler, arguments, String(), &output, &errors, &code)) {
		r_error = "le compilateur C# « " + tool.compiler + " » ne se lance pas";
	} else if (code != 0 || !FileAccess::exists(program)) {
		// « dossier/src/Joueur.cs(12,5): error CS1002: ... » devient « res://Joueur.cs(12,5): ... ».
		String text = str_replace(errors + "\n" + output, "\\", "/");
		text = str_replace(text, str_replace(source_dir, "\\", "/") + "/", "res://");
		std::vector<String> kept;
		for (const String &line : str_split(text, "\n", false)) {
			// Les erreurs elles-mêmes (« fichier(ligne,colonne): error CS... »), sans le résumé
			// du compilateur ; cinq au plus.
			if (line.find("error") != String::npos && line.find("Compilation failed") == String::npos && kept.size() < 5) {
				kept.push_back(str_strip(line));
			}
		}
		r_error = kept.empty() ? str_strip(text) : str_join(kept, "\n");
		if (r_error.empty()) {
			r_error = "la compilation C# a échoué";
		}
	}
	last_build.error = r_error;
	return r_error.empty();
}

int next_script_number = 1;
uint64_t next_generation = 1;

} // namespace

// --- Programme d'un langage -------------------------------------------------------------
class PontHost {
	Language language;
	bool for_game;
	Process::Channel channel;
	bool started = false;
	bool dead = false; // arrêté sur un problème : on ne le relance pas pendant la partie
	String dead_reason;
	String error_file;
	std::vector<Variant> kept; // objets créés par les scripts, gardés en vie
	int depth = 0;

	void _fail(const String &p_reason);
	void _reply(const Variant &p_value);
	void _reply_error(const String &p_message);
	void _handle(const String &p_kind, const Array &p_message);

public:
	uint64_t generation = 0;

	bool is_dead() const { return dead; }
	const String &get_dead_reason() const { return dead_reason; }
	bool ensure_started(const String &p_path, const String &p_source, String &r_error);
	// Envoie une demande et sert le programme jusqu'à sa réponse.
	bool command(const String &p_line, Variant &r_value, String &r_error);
	void post(const String &p_line);
	void stop();

	PontHost(Language p_language, bool p_for_game) :
			language(p_language), for_game(p_for_game) {}
};

namespace {
PontHost *game_hosts[LANG_MAX] = {};
PontHost *check_hosts[LANG_MAX] = {};

PontHost *_get_host(Language p_language, bool p_for_game) {
	PontHost *&host = (p_for_game ? game_hosts : check_hosts)[p_language];
	if (!host) {
		host = new PontHost(p_language, p_for_game);
	}
	return host;
}

int _timeout_ms() {
	static int timeout = 0;
	if (timeout == 0) {
		const char *value = getenv("MEX_PONT_DELAI");
		timeout = value ? atoi(value) : 0;
		if (timeout <= 0) {
			timeout = 10000;
		}
	}
	return timeout;
}
} // namespace

void PontHost::_fail(const String &p_reason) {
	dead = true;
	dead_reason = p_reason;
	channel.stop();
	started = false;
	kept.clear();
}

bool PontHost::ensure_started(const String &p_path, const String &p_source, String &r_error) {
	if (started && channel.is_open()) {
		return true;
	}
	if (dead) {
		r_error = dead_reason;
		return false;
	}
	const Tool &tool = get_tool(language);
	if (!tool.found) {
		r_error = _missing_tool_message(language);
		if (for_game) {
			_fail(r_error);
		}
		return false;
	}
	String program = tool.program;
	std::vector<String> arguments;
	if (language == LANG_CSHARP) {
		String built;
		if (!_build_csharp(for_game ? String() : p_path, for_game ? String() : p_source, built, r_error)) {
			return false; // l'erreur de compilation n'arrête pas tout : elle peut être corrigée
		}
		if (program.empty()) {
			program = built;
		} else {
			arguments.push_back("--debug"); // Mono : numéros de ligne dans les erreurs
			arguments.push_back(built);
		}
		arguments.push_back("--sources");
		arguments.push_back(path_join(path_get_base_dir(built), "src"));
	} else {
		arguments.push_back(_helper_path(language));
	}
	String folder = ProjectSettings::get_singleton() ? ProjectSettings::get_singleton()->get_resource_path() : String();
	if (folder.empty() || !FileAccess::dir_exists(folder)) {
		folder.clear();
	}
	error_file = path_join(get_work_dir(), String(LANGUAGES[language].extension) + (for_game ? "-erreurs.txt" : "-verification-erreurs.txt"));
	FileAccess::make_dir_recursive(get_work_dir());
	if (!channel.start(program, arguments, folder, error_file)) {
		r_error = "« " + program + " » ne se lance pas.";
		if (for_game) {
			_fail(r_error);
		}
		return false;
	}
	started = true;
	generation = next_generation++;
	return true;
}

void PontHost::post(const String &p_line) {
	if (started && channel.is_open()) {
		channel.write_line(p_line);
	}
}

void PontHost::stop() {
	channel.stop();
	started = false;
	dead = false;
	dead_reason.clear();
	kept.clear();
	depth = 0;
}

bool PontHost::command(const String &p_line, Variant &r_value, String &r_error) {
	if (!started || !channel.is_open()) {
		r_error = dead ? dead_reason : String(LANGUAGES[language].name) + " n'est pas lancé.";
		return false;
	}
	if (depth > 64) {
		r_error = "trop d'appels imbriqués entre MEX et " + String(LANGUAGES[language].name) + " (récursion sans fin ?)";
		return false;
	}
	const char *name = LANGUAGES[language].name;
	if (!channel.write_line(p_line)) {
		_fail(String(name) + " s'est arrêté.");
		r_error = dead_reason;
		return false;
	}
	depth++;
	bool result = false;
	while (true) {
		String line;
		if (!channel.read_line(line, _timeout_ms())) {
			if (channel.is_open()) {
				_fail(vformat("%s ne répond plus depuis %d secondes (boucle sans fin dans un script ?) : il est arrêté.", name, _timeout_ms() / 1000));
			} else {
				// Ce que le programme a écrit en s'arrêtant aide à comprendre.
				String details = str_strip(FileAccess::get_file_as_string(error_file));
				if (details.size() > 1500) {
					details = "..." + details.substr(details.size() - 1500);
				}
				_fail(String(name) + " s'est arrêté." + (details.empty() ? String() : "\n" + details));
			}
			r_error = dead_reason;
			break;
		}
		if (line.empty()) {
			continue;
		}
		Variant parsed;
		if (line[0] != '[' || !JSON::parse(line, parsed) || parsed.get_type() != Variant::ARRAY || parsed.as_array().is_empty()) {
			print_line(line); // le script a écrit directement sur sa sortie
			continue;
		}
		const Array message = parsed.as_array();
		const String kind = message[0].as_string();
		if (kind == "ok") {
			r_value = message.size() > 1 ? _decode(message[1]) : Variant();
			result = true;
			break;
		}
		if (kind == "err") {
			r_error = message.size() > 1 ? message[1].as_string() : String("erreur");
			break;
		}
		_handle(kind, message);
		if (!started) {
			r_error = dead_reason;
			break;
		}
	}
	depth--;
	return result;
}

void PontHost::_reply(const Variant &p_value) {
	String line = "[\"r\",";
	_encode(p_value, line);
	line += ']';
	channel.write_line(line);
}

void PontHost::_reply_error(const String &p_message) {
	String line = "[\"e\",";
	_encode_string(p_message, line);
	line += ']';
	channel.write_line(line);
}

void PontHost::_handle(const String &p_kind, const Array &p_message) {
	const int count = p_message.size();
	if (p_kind == "print") {
		print_line(count > 1 ? p_message[1].as_string() : String());
		return;
	}
	if (p_kind == "error") {
		print_error(count > 1 ? p_message[1].as_string() : String());
		return;
	}
	if (p_kind == "global") {
		const String name = count > 1 ? p_message[1].as_string() : String();
		if (Engine::get_singleton()->has_singleton(name)) {
			_reply(Variant(Engine::get_singleton()->get_singleton_object(name)));
		} else if (ClassDB::class_exists(name)) {
			String line = "[\"r\",{\"_k\":";
			_encode_string(name, line);
			line += "}]";
			channel.write_line(line);
		} else {
			_reply(Variant());
		}
		return;
	}
	if (p_kind == "globals") {
		// Noms à rendre globaux dans le langage : objets uniques (Input, chargements
		// automatiques du projet...) et classes.
		Array singletons, classes;
		for (const String &name : Engine::get_singleton()->get_singleton_names()) {
			singletons.push_back(name);
		}
		std::vector<String> class_names;
		ClassDB::get_class_list(&class_names);
		for (const String &name : class_names) {
			classes.push_back(name);
		}
		Dictionary reply;
		reply["s"] = singletons;
		reply["k"] = classes;
		_reply(reply);
		return;
	}
	if (p_kind == "new") {
		const String name = count > 1 ? p_message[1].as_string() : String();
		if (!ClassDB::can_instantiate(name)) {
			_reply_error("la classe '" + name + "' n'existe pas ou ne peut pas être créée");
			return;
		}
		Object *object = ClassDB::instantiate(name);
		const Variant value(object);
		if (Object::cast_to<RefCounted>(object)) {
			kept.push_back(value);
		}
		_reply(value);
		return;
	}
	if (p_kind == "load") {
		const String path = count > 1 ? p_message[1].as_string() : String();
		const Ref<Resource> resource = ResourceLoader::load(path);
		if (resource.is_null()) {
			_reply_error("impossible de charger '" + path + "'");
			return;
		}
		kept.push_back(Variant(resource));
		_reply(Variant(resource));
		return;
	}
	if (p_kind == "constant") {
		int64_t value = 0;
		if (count > 2 && ClassDB::get_integer_constant(p_message[1].as_string(), p_message[2].as_string(), value)) {
			_reply(Variant(value));
		} else {
			_reply_error("'" + (count > 2 ? p_message[2].as_string() : String()) + "' n'existe pas dans la classe " + (count > 1 ? p_message[1].as_string() : String()));
		}
		return;
	}
	Object *object = count > 1 ? ObjectDB::get_instance((ObjectID)p_message[1].as_int()) : nullptr;
	if (p_kind == "valid") {
		_reply(Variant(object != nullptr));
		return;
	}
	if (!object) {
		_reply_error("l'objet n'existe plus (il a été libéré)");
		return;
	}
	const String name = count > 2 ? p_message[2].as_string() : String();
	if (p_kind == "get") {
		bool valid = false;
		const Variant value = object->get(name, &valid);
		if (valid) {
			_reply(value);
		} else if (object->has_signal(name)) {
			_reply(Variant(Signal(object, name)));
		} else {
			_reply_error("'" + name + "' n'existe pas sur un objet de type " + object->get_class());
		}
		return;
	}
	if (p_kind == "set") {
		bool valid = false;
		object->set(name, count > 3 ? _decode(p_message[3]) : Variant(), &valid);
		if (valid) {
			_reply(Variant());
		} else {
			_reply_error("la propriété '" + name + "' n'existe pas sur un objet de type " + object->get_class());
		}
		return;
	}
	if (p_kind == "call") {
		std::vector<Variant> arguments;
		if (count > 3 && p_message[3].get_type() == Variant::ARRAY) {
			const Array list = p_message[3].as_array();
			for (int i = 0; i < list.size(); i++) {
				arguments.push_back(_decode(list[i]));
			}
		}
		std::vector<const Variant *> pointers;
		for (const Variant &argument : arguments) {
			pointers.push_back(&argument);
		}
		CallError call_error;
		const Variant value = object->callp(name, pointers.empty() ? nullptr : pointers.data(), (int)pointers.size(), call_error);
		switch (call_error.error) {
			case CallError::CALL_OK:
				_reply(value);
				break;
			case CallError::CALL_ERROR_INVALID_METHOD:
				_reply_error("la méthode '" + name + "' n'existe pas sur un objet de type " + object->get_class());
				break;
			case CallError::CALL_ERROR_TOO_MANY_ARGUMENTS:
			case CallError::CALL_ERROR_TOO_FEW_ARGUMENTS:
				_reply_error(vformat("la méthode '%s' attend %d argument(s), %d reçu(s)", name.c_str(), call_error.expected, (int)pointers.size()));
				break;
			default:
				_reply_error("appel de '" + name + "' impossible (argument incorrect)");
		}
		return;
	}
	if (p_kind == "members") {
		// Noms des méthodes et des propriétés : le script sait ainsi si « objet.nom » est un
		// appel ou une lecture.
		Array methods, properties;
		std::set<String> seen;
		for (ClassInfo *info = object->get_class_info(); info; info = info->parent_ptr) {
			for (const auto &entry : info->methods) {
				if (seen.insert(entry.first).second) {
					methods.push_back(entry.first);
				}
			}
		}
		if (Script *script = Object::cast_to<Script>(object->get_script().as_object())) {
			std::vector<String> names;
			if (PontScript *pont = Object::cast_to<PontScript>(script)) {
				names = pont->get_description().methods;
			} else if (MexScript *mx = Object::cast_to<MexScript>(script)) {
				mx->get_method_list(&names);
			}
			for (const String &method : names) {
				if (seen.insert(method).second) {
					methods.push_back(method);
				}
			}
		}
		std::vector<PropertyInfo> list;
		object->get_property_list(&list);
		for (const PropertyInfo &property : list) {
			if (!(property.usage & (PROPERTY_USAGE_CATEGORY | PROPERTY_USAGE_GROUP))) {
				properties.push_back(property.name);
			}
		}
		Dictionary reply;
		reply["m"] = methods;
		reply["p"] = properties;
		_reply(reply);
		return;
	}
	_reply_error("demande inconnue : " + p_kind);
}

// --- Fonctions publiques ----------------------------------------------------------------
namespace Pont {

const LanguageInfo &get_language_info(Language p_language) {
	return LANGUAGES[p_language];
}

int find_language(const String &p_path_or_extension) {
	const String extension = p_path_or_extension.find('.') == String::npos ? str_to_lower(p_path_or_extension) : path_get_extension(p_path_or_extension);
	for (int i = 0; i < LANG_MAX; i++) {
		if (extension == LANGUAGES[i].extension) {
			return i;
		}
	}
	return -1;
}

String get_work_dir() {
	if (work_dir.empty()) {
		if (const char *forced = getenv("MEX_PONT_DOSSIER")) {
			work_dir = forced;
		}
		if (work_dir.empty()) {
			if (char *pref = SDL_GetPrefPath("Metoushela", "MEX")) {
				work_dir = path_join(String(pref) + "pont", MEX_VERSION);
				SDL_free(pref);
			} else {
				work_dir = (std::filesystem::temp_directory_path() / "mex-pont").u8string();
			}
		}
	}
	return work_dir;
}

const Tool &get_tool(Language p_language, bool p_refresh) {
	if (!tools_searched[p_language] || p_refresh) {
		tools_searched[p_language] = true;
		if (check_hosts[p_language]) {
			check_hosts[p_language]->stop(); // la prochaine vérification emploiera l'outil trouvé
		}
		_search_tool(p_language, tools[p_language]);
	}
	return tools[p_language];
}

String get_tool_setting(const String &p_key) {
	_load_tool_settings();
	const auto it = tool_settings.find(p_key);
	return it == tool_settings.end() ? String() : it->second;
}

void set_tool_setting(const String &p_key, const String &p_program) {
	_load_tool_settings();
	if (p_program.empty()) {
		tool_settings.erase(p_key);
	} else {
		tool_settings[p_key] = p_program;
	}
	String text = "# Emplacement des outils des langages de script (Aide > Langages de script).\n";
	for (const auto &entry : tool_settings) {
		text += entry.first + "=" + entry.second + "\n";
	}
	const String file = _settings_file();
	if (!file.empty()) {
		FileAccess::write_string(file, text);
	}
	for (int i = 0; i < LANG_MAX; i++) {
		tools_searched[i] = false;
		if (check_hosts[i]) {
			check_hosts[i]->stop();
		}
	}
}

void clear_caches() {
	last_build = CSharpBuild();
	for (int i = 0; i < LANG_MAX; i++) {
		tools_searched[i] = false;
		if (check_hosts[i]) {
			check_hosts[i]->stop();
		}
	}
}

void stop_all() {
	for (int i = 0; i < LANG_MAX; i++) {
		if (game_hosts[i]) {
			game_hosts[i]->stop();
		}
	}
}

static void _fill_description(const Variant &p_reply, Description &r_description) {
	r_description = Description();
	r_description.valid = true;
	if (p_reply.get_type() != Variant::DICTIONARY) {
		return;
	}
	const Dictionary reply = p_reply.as_dictionary();
	r_description.base = reply.get("extends", "Node").as_string();
	const bool floats = reply.get("floats", false).as_bool();
	const Array methods = reply.get("methods", Array()).as_array();
	for (int i = 0; i < methods.size(); i++) {
		r_description.methods.push_back(methods[i].as_string());
	}
	const Array signals = reply.get("signals", Array()).as_array();
	for (int i = 0; i < signals.size(); i++) {
		r_description.signals.push_back(signals[i].as_string());
	}
	const Array exports = reply.get("exports", Array()).as_array();
	for (int i = 0; i < exports.size(); i++) {
		const Array pair = exports[i].as_array();
		if (pair.size() < 2) {
			continue;
		}
		Variant value = pair[1];
		if (floats && value.get_type() == Variant::INT) {
			value = Variant((double)value.as_int()); // ce langage ne distingue pas 200 de 200.0
		}
		r_description.exports.push_back({ pair[0].as_string(), value });
	}
}

static String _load_line(int p_number, const String &p_path, const String &p_source) {
	String disk_path;
	if (ProjectSettings::get_singleton()) {
		disk_path = ProjectSettings::get_singleton()->globalize_path(p_path);
		if (!FileAccess::exists(disk_path) || str_begins_with(disk_path, "res://")) {
			disk_path.clear();
			const int language = find_language(p_path);
			if (language >= 0 && language != LANG_CSHARP && !PackedData::get_pack_path().empty()) {
				disk_path = _extracted_path((Language)language, p_path);
			}
		}
	}
	String line = "[\"load\"," + itos(p_number) + ",";
	_encode_string(p_path, line);
	line += ',';
	_encode_string(p_source, line);
	line += ',';
	_encode_string(disk_path, line);
	line += ']';
	return line;
}

static bool _load_in_host(PontHost *p_host, int p_number, const String &p_path, const String &p_source, Description &r_description) {
	r_description = Description();
	String error;
	if (!p_host->ensure_started(p_path, p_source, error)) {
		r_description.error = error;
		r_description.tool_missing = !get_tool((Language)find_language(p_path)).found;
		r_description.error_line = _find_error_line(error, p_path);
		return false;
	}
	Variant reply;
	if (!p_host->command(_load_line(p_number, p_path, p_source), reply, error)) {
		// Messages des programmes d'aide (modules/pont/aides) pour un fichier sans script.
		r_description.not_a_script = error.find(": le script doit ") != String::npos || error.find(": le fichier doit contenir une classe publique") != String::npos;
		r_description.error = error;
		r_description.error_line = _find_error_line(error, p_path);
		return false;
	}
	_fill_description(reply, r_description);
	if (!ClassDB::class_exists(r_description.base)) {
		r_description.valid = false;
		r_description.error = "Classe de base inconnue : '" + r_description.base + "'.";
		r_description.error_line = 1;
		return false;
	}
	return true;
}

bool describe(Language p_language, const String &p_path, const String &p_source, Description &r_description) {
	PontHost *host = _get_host(p_language, false);
	if (host->is_dead()) {
		host->stop(); // une vérification repart toujours d'un programme en état de marche
	}
	if (p_language == LANG_CSHARP) {
		host->stop(); // le programme C# est recompilé : on relance le nouveau
	}
	const bool ok = _load_in_host(host, next_script_number++, p_path, p_source, r_description);
	if (host->is_dead()) {
		host->stop();
	}
	return ok;
}

String get_template(Language p_language, const String &p_base_class, const String &p_file_name) {
	String name = path_get_basename(path_get_file(p_file_name));
	String class_name;
	bool upper = true;
	for (const char c : name) {
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9' && !class_name.empty())) {
			class_name += upper && c >= 'a' && c <= 'z' ? (char)(c - 32) : c;
			upper = false;
		} else {
			upper = true;
		}
	}
	if (class_name.empty()) {
		class_name = "MonScript";
	}
	const String base = p_base_class.empty() ? String("Node") : p_base_class;
	String text;
	switch (p_language) {
		case LANG_LUA:
			text = "-- Script Lua pour MEX, exécuté par le Lua installé sur l'ordinateur.\n"
				   "local %C = { extends = \"%B\" }\n\n"
				   "-- Variables réglables dans l'inspecteur.\n"
				   "%C.export = { vitesse = 200.0 }\n\n"
				   "function %C:_ready()\n"
				   "\tprint(\"Bonjour depuis Lua : \" .. self.name)\n"
				   "end\n\n"
				   "function %C:_process(delta)\n"
				   "end\n\n"
				   "return %C\n";
			break;
		case LANG_JAVASCRIPT:
			text = "// Script JavaScript pour MEX, exécuté par Node.js installé sur l'ordinateur.\n"
				   "class %C {\n"
				   "\tstatic extends = \"%B\";\n"
				   "\t// Variables réglables dans l'inspecteur.\n"
				   "\tstatic exports = { vitesse: 200.0 };\n\n"
				   "\t_ready() {\n"
				   "\t\tprint(\"Bonjour depuis JavaScript : \" + this.name);\n"
				   "\t}\n\n"
				   "\t_process(delta) {\n"
				   "\t}\n"
				   "}\n\n"
				   "module.exports = %C;\n";
			break;
		case LANG_PYTHON:
			text = "# Script Python pour MEX, exécuté par le Python installé sur l'ordinateur.\n"
				   "class %C(Script):\n"
				   "    extends = \"%B\"\n"
				   "    # Variables réglables dans l'inspecteur.\n"
				   "    exports = {\"vitesse\": 200.0}\n\n"
				   "    def _ready(self):\n"
				   "        print(\"Bonjour depuis Python :\", self.name)\n\n"
				   "    def _process(self, delta):\n"
				   "        pass\n";
			break;
		case LANG_CSHARP:
			text = "// Script C# pour MEX, compilé par le compilateur C# installé sur l'ordinateur.\n"
				   "// Le nom de la classe doit être celui du fichier.\n"
				   "using Mex;\n\n"
				   "[Extends(\"%B\")]\n"
				   "public class %C : NodeScript\n"
				   "{\n"
				   "\t// Variable réglable dans l'inspecteur.\n"
				   "\t[Export] public double vitesse = 200.0;\n\n"
				   "\tpublic void _ready()\n"
				   "\t{\n"
				   "\t\tPrint(\"Bonjour depuis C# : \" + self.name);\n"
				   "\t}\n\n"
				   "\tpublic void _process(double delta)\n"
				   "\t{\n"
				   "\t}\n"
				   "}\n";
			if (class_name != name) {
				class_name = str_is_valid_identifier(name) ? name : class_name;
			}
			break;
		default:
			break;
	}
	return str_replace(str_replace(text, "%C", class_name), "%B", base);
}

} // namespace Pont

// --- Instance ---------------------------------------------------------------------------
class PontScriptInstance : public ScriptInstance {
	friend class PontScript;
	Object *owner = nullptr;
	Ref<PontScript> script;
	PontHost *host = nullptr;
	uint64_t generation = 0;
	bool error_shown = false;

	bool _usable() const { return host && host->generation == generation && !host->is_dead(); }
	String _head(const char *p_kind) const { return String("[\"") + p_kind + "\"," + itos((int64_t)owner->get_instance_id()) + ","; }
	bool _is_export(const String &p_name) const {
		for (const auto &entry : script->description.exports) {
			if (entry.first == p_name) {
				return true;
			}
		}
		return false;
	}
	void _report(const String &p_error) {
		if (host->is_dead()) {
			if (!error_shown) {
				error_shown = true;
				print_error("Script : " + script->script_path + " - " + p_error);
			}
		} else {
			print_error("Script : " + p_error);
		}
	}

public:
	virtual bool set(const String &p_name, const Variant &p_value) override {
		if (!_is_export(p_name) || !_usable()) {
			return false;
		}
		String line = _head("setv");
		_encode_string(p_name, line);
		line += ',';
		_encode(p_value, line);
		line += ']';
		Variant reply;
		String error;
		if (!host->command(line, reply, error)) {
			_report(error);
		}
		return true;
	}
	virtual bool get(const String &p_name, Variant &r_value) const override {
		if (!_is_export(p_name) || !_usable()) {
			return false;
		}
		String line = _head("getv");
		_encode_string(p_name, line);
		line += ']';
		String error;
		return host->command(line, r_value, error);
	}
	virtual void get_property_list(std::vector<PropertyInfo> *p_list) const override { script->get_script_property_list(p_list); }
	virtual bool has_method(const String &p_method) const override { return script->has_method(p_method); }
	virtual Variant callp(const String &p_method, const Variant **p_args, int p_argc, CallError &r_error) override {
		if (!script->has_method(p_method)) {
			r_error.error = CallError::CALL_ERROR_INVALID_METHOD;
			return Variant();
		}
		r_error.error = CallError::CALL_OK;
		if (!_usable()) {
			return Variant();
		}
		String line = _head("call");
		_encode_string(p_method, line);
		line += ",[";
		for (int i = 0; i < p_argc; i++) {
			if (i) {
				line += ',';
			}
			_encode(*p_args[i], line);
		}
		line += "]]";
		Variant reply;
		String error;
		if (!host->command(line, reply, error)) {
			_report(error);
			return Variant();
		}
		return reply;
	}
	virtual Ref<Script> get_script() const override { return script; }
	virtual ~PontScriptInstance() {
		if (_usable()) {
			host->post(String("[\"free\",") + itos((int64_t)owner->get_instance_id()) + "]");
		}
	}
};

// --- Script -----------------------------------------------------------------------------
PontScript::PontScript() {
	number = next_script_number++;
}

Error PontScript::reload() {
	loaded_generation = 0;
	warned = false;
	if (ScriptServer::is_scripting_enabled()) {
		PontHost *host = _get_host(language, true);
		if (Pont::_load_in_host(host, number, script_path, source, description)) {
			loaded_generation = host->generation;
		}
	} else {
		Pont::describe(language, script_path, source, description);
	}
	if (!description.valid) {
		print_error("Script : " + (description.error.find(script_path) == String::npos ? script_path + " - " : String()) + description.error);
		warned = true; // déjà dit : pas de second message à l'attachement
		return ERR_PARSE_ERROR;
	}
	return OK;
}

ScriptInstance *PontScript::instance_create(Object *p_owner) {
	ERR_FAIL_NULL_V(p_owner, nullptr);
	PontHost *host = _get_host(language, true);
	String error;
	// Le programme du jeu a pu être relancé depuis le chargement du script (nouvelle partie),
	// ou le script n'a été que vérifié par l'éditeur : on le lui fait charger.
	if (!host->is_dead() && (loaded_generation == 0 || loaded_generation != host->generation || !description.valid)) {
		if (Pont::_load_in_host(host, number, script_path, source, description)) {
			loaded_generation = host->generation;
		} else {
			loaded_generation = 0;
		}
	}
	if (host->is_dead() || !description.valid || loaded_generation == 0) {
		if (!warned) {
			warned = true;
			const String reason = host->is_dead() ? host->get_dead_reason() : description.error;
			print_error("Script : " + (reason.find(script_path) == String::npos ? script_path + " - " : String()) + reason);
		}
		return nullptr;
	}
	if (!ClassDB::is_parent_class(p_owner->get_class(), description.base)) {
		print_error(vformat("Script : %s étend '%s' et ne peut pas être attaché à un objet de type '%s'.", script_path.c_str(), description.base.c_str(), p_owner->get_class().c_str()));
		return nullptr;
	}
	String line = "[\"new\"," + itos(number) + "," + itos((int64_t)p_owner->get_instance_id()) + ",";
	_encode_string(p_owner->get_class(), line);
	line += ',';
	_encode_string(script_path, line);
	line += ']';
	Variant reply;
	if (!host->command(line, reply, error)) {
		print_error("Script : " + (error.find(script_path) == String::npos ? script_path + " - " : String()) + error);
		return nullptr;
	}
	PontScriptInstance *instance = new PontScriptInstance;
	instance->owner = p_owner;
	instance->script = Ref<PontScript>(this);
	instance->host = host;
	instance->generation = host->generation;
	return instance;
}

bool PontScript::has_method(const String &p_method) const {
	return std::find(description.methods.begin(), description.methods.end(), p_method) != description.methods.end();
}

bool PontScript::has_script_signal(const String &p_signal) const {
	return std::find(description.signals.begin(), description.signals.end(), p_signal) != description.signals.end();
}

void PontScript::get_script_signal_list(std::vector<MethodInfo> *p_list) const {
	for (const String &signal : description.signals) {
		MethodInfo info;
		info.name = signal;
		p_list->push_back(info);
	}
}

void PontScript::get_script_property_list(std::vector<PropertyInfo> *p_list) const {
	if (description.exports.empty()) {
		return;
	}
	p_list->push_back(PropertyInfo(Variant::NIL, "Variables du script", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_CATEGORY));
	for (const auto &entry : description.exports) {
		p_list->push_back(PropertyInfo(entry.second.get_type(), entry.first, PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT | PROPERTY_USAGE_SCRIPT_VARIABLE));
	}
}

bool PontScript::get_property_default_value(const String &p_name, Variant &r_value) const {
	for (const auto &entry : description.exports) {
		if (entry.first == p_name) {
			r_value = entry.second;
			return true;
		}
	}
	return false;
}

// --- Chargement -------------------------------------------------------------------------
void ResourceFormatLoaderPont::get_recognized_extensions(std::vector<String> *p_extensions) const {
	for (int i = 0; i < LANG_MAX; i++) {
		p_extensions->push_back(LANGUAGES[i].extension);
	}
}

Ref<Resource> ResourceFormatLoaderPont::load(const String &p_path, Error *r_error) {
	Error err = OK;
	const String code = FileAccess::get_file_as_string(p_path, &err);
	if (r_error) {
		*r_error = err;
	}
	const int language = Pont::find_language(p_path);
	if (err != OK || language < 0) {
		return Ref<Resource>();
	}
	Ref<PontScript> script;
	script.instantiate();
	script->set_language((Pont::Language)language);
	script->set_script_path(p_path);
	script->set_source_code(code);
	script->reload(); // un script invalide reste chargé pour pouvoir être corrigé dans l'éditeur
	return script;
}

void register_pont_types() {
	GDREGISTER_CLASS(PontScript);
	ResourceLoader::add_loader(new ResourceFormatLoaderPont);
}

void unregister_pont_types() {
	for (int i = 0; i < LANG_MAX; i++) {
		delete game_hosts[i];
		game_hosts[i] = nullptr;
		delete check_hosts[i];
		check_hosts[i] = nullptr;
	}
}
