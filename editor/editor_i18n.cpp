#include "editor_i18n.h"

#include "core/io/file_access.h"

#include <SDL.h>

#include <algorithm>
#include <cstring>
#include <deque>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>

// Posé dans thirdparty/imgui/imgui.cpp.
extern const char *(*GImGuiMexTranslate)(const char *text, const char **text_end);

// Langues incorporées (cmake/embarquer_langues.cmake).
struct MexLangFile {
	const char *name;
	const unsigned char *data;
	unsigned int size;
};
extern const int MEX_LANG_FILE_COUNT;
extern const MexLangFile MEX_LANG_FILES[];

namespace {

namespace fs = std::filesystem;

struct Loaded {
	EditorI18n::Language info;
	std::string text; // contenu du fichier
};

std::vector<Loaded> loaded;
std::vector<EditorI18n::Language> languages;
String current = "fr";

// Textes de la langue active. Les chaînes vivent dans des « deque » : leur adresse ne change
// pas, ImGui peut les garder le temps d'une image.
std::deque<std::string> keys, values, composed;
std::unordered_map<std::string_view, const std::string *> table;
std::unordered_map<std::string_view, const std::string *> composed_table;
std::deque<std::string> composed_keys;

std::string unescape(std::string_view p_text) {
	std::string out;
	out.reserve(p_text.size());
	for (size_t i = 0; i < p_text.size(); i++) {
		if (p_text[i] == '\\' && i + 1 < p_text.size()) {
			const char next = p_text[++i];
			out += next == 'n' ? '\n' : (next == 't' ? '\t' : next);
		} else {
			out += p_text[i];
		}
	}
	return out;
}

// Suite des conversions printf d'un texte (« %d », « %s », « %.1f »...) : une traduction doit
// garder exactement les mêmes, dans le même ordre, sinon elle est refusée.
std::string format_signature(std::string_view p_text) {
	std::string signature;
	for (size_t i = 0; i + 1 < p_text.size(); i++) {
		if (p_text[i] != '%') {
			continue;
		}
		if (p_text[i + 1] == '%') {
			i++;
			continue;
		}
		size_t end = i + 1;
		while (end < p_text.size() && !std::isalpha((unsigned char)p_text[end])) {
			end++;
		}
		while (end < p_text.size() && (p_text[end] == 'l' || p_text[end] == 'z' || p_text[end] == 'h')) {
			end++;
		}
		if (end < p_text.size()) {
			signature.append(p_text.substr(i, end - i + 1));
			signature += ' ';
		}
		i = end;
	}
	return signature;
}

void parse(Loaded &r_loaded, bool p_fill) {
	std::string_view text = r_loaded.text;
	if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) {
		text.remove_prefix(3);
	}
	int count = 0;
	while (!text.empty()) {
		const size_t end = text.find('\n');
		std::string_view line = text.substr(0, end);
		text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
		if (!line.empty() && line.back() == '\r') {
			line.remove_suffix(1);
		}
		if (line.empty() || line[0] == '#') {
			continue;
		}
		if (line[0] == '@') {
			const size_t space = line.find(' ');
			const std::string_view key = line.substr(1, space == std::string_view::npos ? line.size() - 1 : space - 1);
			const std::string value(space == std::string_view::npos ? std::string_view() : line.substr(space + 1));
			if (key == "code") {
				r_loaded.info.code = value;
			} else if (key == "nom") {
				r_loaded.info.name = value;
			} else if (key == "police") {
				r_loaded.info.cjk = value == "cjk";
			}
			continue;
		}
		const size_t tab = line.find('\t');
		if (tab == std::string_view::npos || tab == 0 || tab + 1 >= line.size()) {
			continue; // pas encore traduit
		}
		const std::string key = unescape(line.substr(0, tab));
		const std::string value = unescape(line.substr(tab + 1));
		if (format_signature(key) != format_signature(value)) {
			continue; // conversions printf différentes : afficher ce texte ferait planter l'éditeur
		}
		count++;
		if (p_fill) {
			keys.push_back(key);
			values.push_back(value);
			table[std::string_view(keys.back())] = &values.back();
		}
	}
	r_loaded.info.count = count;
}

// Ensemble des adresses de début des textes traduits : test rapide avant le parcours complet.
std::unordered_map<const char *, bool> translated_starts;

const char *translate(const char *p_text, const char **r_end) {
	if (!p_text) {
		return p_text;
	}
	const char *end = *r_end ? *r_end : p_text + strlen(p_text);
	if (table.empty() || end <= p_text) {
		*r_end = end;
		return p_text;
	}
	if (translated_starts.count(p_text)) {
		*r_end = end;
		return p_text;
	}
	const std::string_view text(p_text, (size_t)(end - p_text));
	auto found = table.find(text);
	if (found != table.end()) {
		translated_starts[found->second->data()] = true;
		*r_end = found->second->data() + found->second->size();
		return found->second->data();
	}
	auto cached = composed_table.find(text);
	if (cached != composed_table.end()) {
		*r_end = cached->second->data() + cached->second->size();
		return cached->second->data();
	}
	// Texte précédé d'une icône (« [icône]  Enregistrer ») ou suivi de « ... », « : » : la
	// table ne contient que le texte lui-même.
	size_t start = 0;
	while (start < text.size() && ((unsigned char)text[start] >= 0xEE || text[start] == ' ')) {
		// Icônes : caractères de la zone privée (U+E000 et suivants), 3 octets en UTF-8.
		start += (unsigned char)text[start] >= 0xEE ? std::min<size_t>(3, text.size() - start) : 1;
	}
	size_t stop = text.size();
	while (stop > start && (text[stop - 1] == '.' || text[stop - 1] == ':' || text[stop - 1] == ' ')) {
		stop--;
	}
	if ((start == 0 && stop == text.size()) || stop <= start) {
		*r_end = end;
		return p_text;
	}
	found = table.find(text.substr(start, stop - start));
	if (found == table.end()) {
		*r_end = end;
		return p_text;
	}
	composed_keys.emplace_back(text);
	composed.emplace_back(std::string(text.substr(0, start)) + *found->second + std::string(text.substr(stop)));
	composed_table[std::string_view(composed_keys.back())] = &composed.back();
	translated_starts[composed.back().data()] = true;
	*r_end = composed.back().data() + composed.back().size();
	return composed.back().data();
}

} // namespace

namespace EditorI18n {

void scan(const std::vector<String> &p_dirs) {
	loaded.clear();
	languages.clear();
	auto add = [](Loaded &&p_loaded) {
		parse(p_loaded, false);
		if (p_loaded.info.code.empty() || p_loaded.info.code == "fr") {
			return;
		}
		if (p_loaded.info.name.empty()) {
			p_loaded.info.name = p_loaded.info.code;
		}
		for (Loaded &other : loaded) {
			if (other.info.code == p_loaded.info.code) {
				other = std::move(p_loaded); // un fichier remplace la langue incorporée
				return;
			}
		}
		loaded.push_back(std::move(p_loaded));
	};
	for (int i = 0; i < MEX_LANG_FILE_COUNT; i++) {
		if (String(MEX_LANG_FILES[i].name) == "modele.txt") {
			continue; // le modèle à remplir n'est pas une langue
		}
		Loaded entry;
		entry.info.source = "incorporée";
		entry.text.assign((const char *)MEX_LANG_FILES[i].data, MEX_LANG_FILES[i].size);
		add(std::move(entry));
	}
	std::error_code ec;
	for (const String &dir : p_dirs) {
		if (dir.empty() || !fs::is_directory(fs::u8path(dir), ec)) {
			continue;
		}
		std::vector<fs::path> files;
		for (const fs::directory_entry &file : fs::directory_iterator(fs::u8path(dir), ec)) {
			if (file.is_regular_file(ec) && file.path().extension() == ".txt" && file.path().stem() != "modele") {
				files.push_back(file.path());
			}
		}
		std::sort(files.begin(), files.end());
		for (const fs::path &file : files) {
			Loaded entry;
			entry.info.source = file.u8string();
			const std::vector<uint8_t> bytes = FileAccess::get_file_as_bytes(entry.info.source);
			entry.text.assign(bytes.begin(), bytes.end());
			if (entry.info.code.empty()) {
				entry.info.code = file.stem().u8string();
			}
			add(std::move(entry));
		}
	}
	Language french;
	french.code = "fr";
	french.name = "Français";
	french.source = "langue d'origine";
	languages.push_back(french);
	std::sort(loaded.begin(), loaded.end(), [](const Loaded &a, const Loaded &b) { return a.info.name < b.info.name; });
	for (const Loaded &entry : loaded) {
		languages.push_back(entry.info);
	}
}

const std::vector<Language> &get_languages() {
	return languages;
}

bool set_language(const String &p_code) {
	table.clear();
	composed_table.clear();
	translated_starts.clear();
	keys.clear();
	values.clear();
	composed.clear();
	composed_keys.clear();
	GImGuiMexTranslate = nullptr;
	current = "fr";
	if (p_code.empty() || p_code == "fr") {
		return true;
	}
	for (Loaded &entry : loaded) {
		if (entry.info.code == p_code) {
			parse(entry, true);
			current = p_code;
			GImGuiMexTranslate = translate;
			return true;
		}
	}
	return false;
}

String get_language() {
	return current;
}

String detect_system_language() {
	String result = "fr";
	if (SDL_Locale *locales = SDL_GetPreferredLocales()) {
		for (SDL_Locale *locale = locales; locale->language; locale++) {
			const String code = locale->language;
			bool known = code == "fr";
			for (const Language &language : languages) {
				known = known || language.code == code;
			}
			if (known) {
				result = code;
				break;
			}
		}
		SDL_free(locales);
	}
	return result;
}

String tr(const String &p_text) {
	if (table.empty() || p_text.empty()) {
		return p_text;
	}
	const char *end = p_text.data() + p_text.size();
	const char *result = translate(p_text.data(), &end);
	return result == p_text.data() ? p_text : String(result, (size_t)(end - result));
}

String find_system_font() {
	bool cjk = false;
	for (const Language &language : languages) {
		cjk = cjk || (language.code == current && language.cjk);
	}
	if (!cjk) {
		return String();
	}
	static const char *candidates[] = {
		"C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/msyh.ttf", "C:/Windows/Fonts/simhei.ttf", "C:/Windows/Fonts/simsun.ttc",
		"C:/Windows/Fonts/malgun.ttf", "C:/Windows/Fonts/YuGothM.ttc", "C:/Windows/Fonts/meiryo.ttc",
		"/System/Library/Fonts/PingFang.ttc", "/System/Library/Fonts/Hiragino Sans GB.ttc", "/Library/Fonts/Arial Unicode.ttf",
		"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
		"/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc", "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
		"/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
	};
	std::error_code ec;
	for (const char *candidate : candidates) {
		if (fs::is_regular_file(fs::u8path(candidate), ec)) {
			return candidate;
		}
	}
	return String();
}

bool write_template(const String &p_path) {
	// Le modèle incorporé (editor/langues/modele.txt) liste tous les textes de l'éditeur.
	for (int i = 0; i < MEX_LANG_FILE_COUNT; i++) {
		if (String(MEX_LANG_FILES[i].name) == "modele.txt") {
			return FileAccess::write_bytes(p_path, std::vector<uint8_t>(MEX_LANG_FILES[i].data, MEX_LANG_FILES[i].data + MEX_LANG_FILES[i].size)) == OK;
		}
	}
	return false;
}

} // namespace EditorI18n
