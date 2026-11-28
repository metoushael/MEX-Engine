// Langages de l'éditeur de code. MexScript et JavaScript sont définis ici ; Lua, Python, C#,
// JSON, Markdown, GLSL, C et C++ viennent de thirdparty/imguicolortextedit/languages.
#include "editor_code_languages.h"

#include "editor_code_tools.h"

#include "core/object/class_db.h"
#include "modules/mexscript/mexscript.h"

#include "TextEditorLanguages.h"

#include <unordered_set>

namespace CodeLanguages {

namespace {

bool ident_start(ImWchar c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80;
}
bool ident_char(ImWchar c) {
	return ident_start(c) || (c >= '0' && c <= '9');
}

// Identificateur, lettres accentuées comprises.
TextEditor::Iterator read_identifier(TextEditor::Iterator p_start, TextEditor::Iterator p_end) {
	TextEditor::Iterator i = p_start;
	if (i < p_end && ident_start(*i)) {
		while (i < p_end && ident_char(*i)) {
			i++;
		}
	}
	return i;
}

std::string to_utf8(TextEditor::Iterator p_start, TextEditor::Iterator p_end) {
	std::string text;
	for (TextEditor::Iterator i = p_start; i < p_end; i++) {
		char utf8[4];
		text.append(utf8, TextEditor::CodePoint::write(utf8, *i));
	}
	return text;
}

// Noms connus du moteur : classes et fonctions intégrées de MexScript.
const std::unordered_set<std::string> &known_names() {
	static std::unordered_set<std::string> names;
	static size_t class_count = 0;
	std::vector<String> classes;
	ClassDB::get_class_list(&classes);
	if (names.empty() || classes.size() != class_count) {
		class_count = classes.size();
		names.clear();
		names.insert(classes.begin(), classes.end());
		static const char *globals[] = { "Input", "Engine", "OS", "Time", "ProjectSettings", "ResourceLoader", "AudioServer", "Performance", "PI", "TAU", "INF", "NAN" };
		for (const char *name : globals) {
			names.insert(name);
		}
	}
	return names;
}

TextEditor::Iterator mexscript_tokenizer(TextEditor::Iterator p_start, TextEditor::Iterator p_end, TextEditor::Color &r_color) {
	TextEditor::Iterator i = p_start;
	if (i >= p_end) {
		return p_start;
	}
	if (*i == '@') {
		// Annotation : @export, @onready
		i++;
		const TextEditor::Iterator name = read_identifier(i, p_end);
		if (name == i) {
			return p_start;
		}
		r_color = TextEditor::Color::preprocessor;
		return name;
	}
	if (*i == '$') {
		// Chemin de nœud : $Corps/Sprite, $"Mon nœud", $../Voisin
		i++;
		if (i < p_end && (*i == '"' || *i == '\'')) {
			const ImWchar quote = *i;
			i++;
			while (i < p_end && *i != quote) {
				i++;
			}
			if (i < p_end) {
				i++;
			}
		} else {
			while (i < p_end && (ident_char(*i) || *i == '/' || *i == '.')) {
				if (*i == '.') {
					TextEditor::Iterator next = i;
					next++;
					const bool pair = (next < p_end && *next == '.') || (i.hasPrevious() && i.previous() == '.');
					if (!pair) {
						break;
					}
				}
				i++;
			}
		}
		r_color = TextEditor::Color::preprocessor;
		return i;
	}
	if (!ident_start(*i)) {
		return p_start;
	}
	const TextEditor::Iterator end = read_identifier(i, p_end);
	const std::string word = to_utf8(i, end);
	if (CodeTools::is_keyword(word)) {
		return p_start; // coloré par les listes de mots-clés
	}
	static const std::unordered_set<std::string> types = { "int", "float", "bool", "String", "void", "Variant", "Array", "Dictionary", "Callable" };
	if (types.count(word)) {
		return p_start;
	}
	if (known_names().count(word)) {
		r_color = TextEditor::Color::customColor1;
		return end;
	}
	// Nom suivi d'une parenthèse : appel de fonction.
	TextEditor::Iterator after = end;
	while (after < p_end && (*after == ' ' || *after == '\t')) {
		after++;
	}
	if (after < p_end && *after == '(') {
		r_color = TextEditor::Color::customColor2;
		return end;
	}
	// Autres noms, accentués ou non : couleur des noms.
	r_color = TextEditor::Color::identifier;
	return end;
}

const TextEditor::Language *javascript() {
	static bool initialized = false;
	static TextEditor::Language language;
	if (!initialized) {
		language.name = "JavaScript";
		language.singleLineComment = "//";
		language.commentStart = "/*";
		language.commentEnd = "*/";
		language.hasSingleQuotedStrings = true;
		language.hasDoubleQuotedStrings = true;
		language.otherStringStart = "`";
		language.otherStringEnd = "`";
		language.stringEscape = '\\';
		static const char *const keywords[] = {
			"break", "case", "catch", "continue", "debugger", "default", "delete", "do", "else", "export", "extends",
			"finally", "for", "from", "if", "import", "in", "instanceof", "new", "of", "return", "super", "switch",
			"this", "throw", "try", "typeof", "void", "while", "with", "yield", "await", "async", "true", "false",
			"null", "undefined", "NaN", "Infinity", "static", "get", "set"
		};
		for (const char *keyword : keywords) {
			language.keywords.insert(keyword);
		}
		static const char *const declarations[] = { "var", "let", "const", "function", "class", "enum" };
		for (const char *declaration : declarations) {
			language.declarations.insert(declaration);
		}
		language.isPunctuation = TextEditorC::isPunctuation;
		language.getIdentifier = TextEditorC::getIdentifier;
		language.getNumber = TextEditorC::getNumber;
		language.getQualifiedSeparator = TextEditorPython::getQualifiedSeparator;
		initialized = true;
	}
	return &language;
}

struct Extension {
	const char *extension;
	const char *language; // nullptr : texte simple
};
const Extension EXTENSIONS[] = {
	{ "mx", "MexScript" },
	{ "lua", "Lua" },
	{ "js", "JavaScript" },
	{ "mjs", "JavaScript" },
	{ "py", "Python" },
	{ "cs", "C#" },
	{ "json", "JSON" },
	{ "md", "Markdown" },
	{ "glsl", "GLSL" },
	{ "shader", "GLSL" },
	{ "c", "C" },
	{ "h", "C++" },
	{ "cpp", "C++" },
	{ "hpp", "C++" },
	{ "txt", nullptr },
	{ "cfg", nullptr },
	{ "ini", nullptr },
	{ "csv", nullptr },
	{ "mex", nullptr },
	{ "mexignore", nullptr },
	{ "xml", nullptr },
	{ "html", nullptr },
	{ "css", nullptr },
	{ "yml", nullptr },
	{ "yaml", nullptr },
	{ "toml", nullptr },
};

} // namespace

const TextEditor::Language *mexscript() {
	static bool initialized = false;
	static TextEditor::Language language;
	if (!initialized) {
		language.name = "MexScript";
		language.singleLineComment = "#";
		language.hasSingleQuotedStrings = true;
		language.hasDoubleQuotedStrings = true;
		language.stringEscape = '\\';
		language.indentationForBlocks = true;
		static const char *const keywords[] = {
			"if", "elif", "else", "for", "while", "match", "return", "break", "continue", "pass", "and", "or", "not",
			"in", "is", "true", "false", "null", "self"
		};
		for (const char *keyword : keywords) {
			language.keywords.insert(keyword);
		}
		static const char *const declarations[] = {
			"var", "const", "func", "signal", "enum", "extends", "class_name", "static",
			"int", "float", "bool", "String", "void", "Variant", "Array", "Dictionary", "Callable"
		};
		for (const char *declaration : declarations) {
			language.declarations.insert(declaration);
		}
		language.isPunctuation = TextEditorC::isPunctuation;
		language.getIdentifier = TextEditorC::getIdentifier;
		language.getNumber = TextEditorPython::getNumber;
		language.getQualifiedSeparator = TextEditorPython::getQualifiedSeparator;
		language.customTokenizer = mexscript_tokenizer;
		initialized = true;
	}
	return &language;
}

void register_all() {
	static bool done = false;
	if (done) {
		return;
	}
	done = true;
	TextEditorLanguages::registerLanguages();
	TextEditor::RegisterLanguage("MexScript", mexscript, { ".mx" });
	TextEditor::RegisterLanguage("JavaScript", javascript, { ".js", ".mjs" });
}

const TextEditor::Language *for_path(const String &p_path) {
	register_all();
	const String extension = path_get_extension(p_path);
	for (const Extension &entry : EXTENSIONS) {
		if (extension == entry.extension) {
			return entry.language ? TextEditor::LookupLanguage(entry.language) : nullptr;
		}
	}
	return nullptr;
}

String name_for(const TextEditor::Language *p_language) {
	return p_language ? String(p_language->name) : String("Texte");
}

bool is_text_extension(const String &p_extension) {
	for (const Extension &entry : EXTENSIONS) {
		if (p_extension == entry.extension) {
			return true;
		}
	}
	return false;
}

std::vector<std::string> keywords_of(const TextEditor::Language *p_language) {
	std::vector<std::string> list;
	if (p_language) {
		list.insert(list.end(), p_language->keywords.begin(), p_language->keywords.end());
		list.insert(list.end(), p_language->declarations.begin(), p_language->declarations.end());
	}
	return list;
}

} // namespace CodeLanguages
