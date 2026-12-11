#include "user_data.h"

#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/object/class_db.h"
#include "core/string/ustring.h"

#include <cstdlib>
#include <filesystem>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

static String g_user_dir;

// Nom de dossier sans caractère interdit par un système de fichiers.
static String _safe_name(const String &p_name) {
	String out;
	for (unsigned char c : p_name) {
		const bool bad = c < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|';
		out += bad ? '_' : (char)c;
	}
	while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
		out.pop_back();
	}
	return out.empty() ? String("jeu") : out;
}

String user_data_dir() {
	if (!g_user_dir.empty()) {
		return g_user_dir;
	}
	ProjectSettings *ps = ProjectSettings::get_singleton();
	String name = ps ? ps->get_setting("application/user_dir_name").as_string() : String();
	if (name.empty() && ps) {
		name = ps->get_setting("application/name").as_string();
	}
	name = _safe_name(name);
#if defined(__EMSCRIPTEN__)
	return "/userfs/" + name;
#elif defined(_WIN32)
	String base;
	if (const wchar_t *appdata = _wgetenv(L"APPDATA")) {
		base = std::filesystem::path(appdata).u8string();
	}
	if (base.empty()) {
		base = ".";
	}
	return str_replace(base, "\\", "/") + "/MEX/jeux/" + name;
#elif defined(__APPLE__)
	const char *home = getenv("HOME");
	return String(home ? home : ".") + "/Library/Application Support/MEX/jeux/" + name;
#else
	const char *xdg = getenv("XDG_DATA_HOME");
	if (xdg && xdg[0]) {
		return String(xdg) + "/mex/jeux/" + name;
	}
	const char *home = getenv("HOME");
	return String(home && home[0] ? home : ".") + "/.local/share/mex/jeux/" + name;
#endif
}

void set_user_data_dir(const String &p_dir) {
	g_user_dir = p_dir;
	while (g_user_dir.size() > 1 && (g_user_dir.back() == '/' || g_user_dir.back() == '\\')) {
		g_user_dir.pop_back();
	}
}

// Navigateur : « /userfs » est gardé dans IndexedDB ; chaque écriture y est recopiée.
static void _flush(const String &p_path) {
#ifdef __EMSCRIPTEN__
	if (str_begins_with(p_path, "user://")) {
		EM_ASM({
			if (Module.mexSync) {
				Module.mexSyncEncore = true;
				return;
			}
			Module.mexSync = true;
			var fin = function (err) {
				if (Module.mexSyncEncore) {
					Module.mexSyncEncore = false;
					FS.syncfs(false, fin);
				} else {
					Module.mexSync = false;
				}
			};
			try {
				FS.syncfs(false, fin);
			} catch (e) {
				Module.mexSync = false;
			}
		});
	}
#else
	(void)p_path;
#endif
}

bool FileAccessSingleton::file_exists(const String &p_path) {
	return FileAccess::exists(p_path);
}

String FileAccessSingleton::get_file_as_string(const String &p_path) {
	return FileAccess::get_file_as_string(p_path);
}

bool FileAccessSingleton::write_string(const String &p_path, const String &p_text) {
	// Un jeu exporté n'écrit que dans « user:// » : « res:// » est dans son archive.
	const bool ok = FileAccess::write_string(p_path, p_text) == OK;
	if (!ok) {
		print_error("FileAccess.write_string : écriture impossible : " + p_path);
	}
	_flush(p_path);
	return ok;
}

bool FileAccessSingleton::remove(const String &p_path) {
	const bool ok = FileAccess::exists(p_path) && FileAccess::remove(p_path) == OK;
	_flush(p_path);
	return ok;
}

String FileAccessSingleton::get_user_data_dir() {
	return user_data_dir();
}

void FileAccessSingleton::_bind_methods() {
	ClassDB::bind_method(D_METHOD("file_exists", "path"), &FileAccessSingleton::file_exists);
	ClassDB::bind_method(D_METHOD("get_file_as_string", "path"), &FileAccessSingleton::get_file_as_string);
	ClassDB::bind_method(D_METHOD("write_string", "path", "text"), &FileAccessSingleton::write_string);
	ClassDB::bind_method(D_METHOD("remove", "path"), &FileAccessSingleton::remove);
	ClassDB::bind_method(D_METHOD("get_user_data_dir"), &FileAccessSingleton::get_user_data_dir);
}
