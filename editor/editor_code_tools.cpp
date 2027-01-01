// Outils de l'éditeur de code : voir editor_code_tools.h.
#include "editor_code_tools.h"

#include "core/config/engine.h"
#include "core/object/class_db.h"
#include "core/variant/variant.h"
#include "modules/mexscript/mexscript.h"
#include "modules/mexscript/mexscript_parser.h"

#include <functional>
#include <algorithm>
#include <map>
#include <set>

namespace CodeTools {

// ---------------------------------------------------------------------------
// Thèmes
// ---------------------------------------------------------------------------
const std::vector<Theme> &get_themes() {
	//   nom, sombre, fond, texte, mot-clé, déclaration, nombre, chaîne, commentaire, ponctuation,
	//   nom connu, annotation, sélection, numéro de ligne, ligne courante, curseur
	static const std::vector<Theme> themes = {
		{ "MEX Nuit", true, 0x171a21, 0xd7dce5, 0xff8a3d, 0x6cb6ff, 0xb5e48c, 0xf2cc60, 0x6b7689, 0xa9b3c4, 0x56d4c5, 0xd2a8ff, 0x2f4a70, 0x4d5668, 0x1f242e, 0xff7a00 },
		{ "MEX Clair", false, 0xfbfbfc, 0x24292f, 0xc2410c, 0x0b62c4, 0x1a7f37, 0x9a5b00, 0x7b8794, 0x57606a, 0x0f766e, 0x7c3aed, 0xcfe3ff, 0xa0a8b3, 0xf0f2f5, 0xe06a00 },
		{ "Sombre+ (VS Code)", true, 0x1e1e1e, 0xd4d4d4, 0xc586c0, 0x569cd6, 0xb5cea8, 0xce9178, 0x6a9955, 0xd4d4d4, 0x4ec9b0, 0xdcdcaa, 0x264f78, 0x858585, 0x2a2a2a, 0xaeafad },
		{ "Clair+ (VS Code)", false, 0xffffff, 0x1f1f1f, 0xaf00db, 0x0000ff, 0x098658, 0xa31515, 0x008000, 0x3b3b3b, 0x267f99, 0x795e26, 0xadd6ff, 0x6e7681, 0xf3f3f3, 0x000000 },
		{ "Monokai", true, 0x272822, 0xf8f8f2, 0xf92672, 0x66d9ef, 0xae81ff, 0xe6db74, 0x88846f, 0xf8f8f2, 0xa6e22e, 0xfd971f, 0x49483e, 0x90908a, 0x2f302a, 0xf8f8f0 },
		{ "Dracula", true, 0x282a36, 0xf8f8f2, 0xff79c6, 0x8be9fd, 0xbd93f9, 0xf1fa8c, 0x6272a4, 0xf8f8f2, 0x50fa7b, 0xffb86c, 0x44475a, 0x6272a4, 0x2f3241, 0xf8f8f2 },
		{ "One Dark", true, 0x282c34, 0xabb2bf, 0xc678dd, 0x61afef, 0xd19a66, 0x98c379, 0x5c6370, 0xabb2bf, 0x56b6c2, 0xe5c07b, 0x3e4451, 0x636d83, 0x2c313c, 0x528bff },
		{ "Nord", true, 0x2e3440, 0xd8dee9, 0x81a1c1, 0x8fbcbb, 0xb48ead, 0xa3be8c, 0x616e88, 0xeceff4, 0x88c0d0, 0xebcb8b, 0x434c5e, 0x616e88, 0x343b49, 0xd8dee9 },
		{ "Tokyo Night", true, 0x1a1b26, 0xc0caf5, 0xbb9af7, 0x7aa2f7, 0xff9e64, 0x9ece6a, 0x565f89, 0x89ddff, 0x2ac3de, 0xe0af68, 0x33467c, 0x3b4261, 0x1f2335, 0xc0caf5 },
		{ "Gruvbox sombre", true, 0x282828, 0xebdbb2, 0xfb4934, 0x83a598, 0xd3869b, 0xb8bb26, 0x928374, 0xebdbb2, 0x8ec07c, 0xfabd2f, 0x504945, 0x7c6f64, 0x32302f, 0xebdbb2 },
		{ "Solarized sombre", true, 0x002b36, 0x93a1a1, 0x859900, 0x268bd2, 0xd33682, 0x2aa198, 0x586e75, 0x93a1a1, 0xb58900, 0xcb4b16, 0x0a4a5a, 0x586e75, 0x073642, 0xeee8d5 },
		{ "Solarized clair", false, 0xfdf6e3, 0x586e75, 0x859900, 0x268bd2, 0xd33682, 0x2aa198, 0x93a1a1, 0x586e75, 0xb58900, 0xcb4b16, 0xe0dbc4, 0x93a1a1, 0xeee8d5, 0x073642 },
		{ "GitHub clair", false, 0xffffff, 0x24292f, 0xcf222e, 0x0550ae, 0x0550ae, 0x0a3069, 0x6e7781, 0x24292f, 0x8250df, 0x953800, 0xb6d7ff, 0x8c959f, 0xf6f8fa, 0x24292f },
		{ "Contraste élevé", true, 0x000000, 0xffffff, 0xffd700, 0x4fc1ff, 0x7cff7c, 0xff9d5c, 0x9be89b, 0xffffff, 0x4ef0d0, 0xff8cf0, 0x1a5fb4, 0xbfbfbf, 0x151515, 0xffffff },
	};
	return themes;
}

const Theme *find_theme(const std::string &p_name) {
	for (const Theme &theme : get_themes()) {
		if (p_name == theme.name) {
			return &theme;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------
// Divers
// ---------------------------------------------------------------------------
std::vector<std::string> split_lines(const std::string &p_source) {
	std::vector<std::string> lines;
	std::string current;
	for (size_t i = 0; i < p_source.size(); i++) {
		const char c = p_source[i];
		if (c == '\r') {
			if (i + 1 < p_source.size() && p_source[i + 1] == '\n') {
				continue;
			}
			lines.push_back(current);
			current.clear();
		} else if (c == '\n') {
			lines.push_back(current);
			current.clear();
		} else {
			current += c;
		}
	}
	lines.push_back(current);
	return lines;
}

static std::string join_lines(const std::vector<std::string> &p_lines) {
	std::string out;
	for (size_t i = 0; i < p_lines.size(); i++) {
		if (i) {
			out += '\n';
		}
		out += p_lines[i];
	}
	return out;
}

int utf8_index(const std::string &p_line, int p_byte_column) {
	int index = 0;
	const int limit = std::min<int>(p_byte_column, (int)p_line.size());
	for (int i = 0; i < limit; i++) {
		if (((unsigned char)p_line[i] & 0xC0) != 0x80) {
			index++;
		}
	}
	return index;
}

int utf8_byte(const std::string &p_line, int p_index) {
	int index = 0;
	for (int i = 0; i < (int)p_line.size(); i++) {
		if (((unsigned char)p_line[i] & 0xC0) != 0x80) {
			if (index == p_index) {
				return i;
			}
			index++;
		}
	}
	return (int)p_line.size();
}

int edit_distance(const std::string &p_a, const std::string &p_b) {
	const int n = (int)p_a.size(), m = (int)p_b.size();
	std::vector<std::vector<int>> d(n + 1, std::vector<int>(m + 1, 0));
	for (int i = 0; i <= n; i++) {
		d[i][0] = i;
	}
	for (int j = 0; j <= m; j++) {
		d[0][j] = j;
	}
	for (int i = 1; i <= n; i++) {
		for (int j = 1; j <= m; j++) {
			const int cost = p_a[i - 1] == p_b[j - 1] ? 0 : 1;
			d[i][j] = std::min({ d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost });
			if (i > 1 && j > 1 && p_a[i - 1] == p_b[j - 2] && p_a[i - 2] == p_b[j - 1]) {
				d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1); // deux lettres inversées
			}
		}
	}
	return d[n][m];
}

std::string closest_word(const std::string &p_word, const std::vector<std::string> &p_candidates) {
	if (p_word.size() < 3) {
		return "";
	}
	const std::string lower = str_to_lower(p_word);
	const int limit = p_word.size() >= 6 ? 2 : 1;
	std::string best;
	int best_distance = limit + 1;
	for (const std::string &candidate : p_candidates) {
		if (candidate == p_word || candidate.empty()) {
			continue;
		}
		if ((int)candidate.size() > (int)p_word.size() + limit || (int)candidate.size() + limit < (int)p_word.size()) {
			continue;
		}
		int distance = edit_distance(p_word, candidate);
		if (str_to_lower(candidate) == lower) {
			distance = 0; // seule la casse diffère
		}
		if (distance < best_distance || (distance == best_distance && candidate < best)) {
			best_distance = distance;
			best = candidate;
		}
	}
	return best_distance <= limit ? best : std::string();
}

// ---------------------------------------------------------------------------
// Analyse lexicale
// ---------------------------------------------------------------------------
const std::vector<std::string> &get_keywords() {
	static const std::vector<std::string> keywords = {
		"if", "elif", "else", "for", "while", "match", "return", "break", "continue", "pass", "var", "const",
		"signal", "extends", "and", "or", "not", "in", "is", "enum", "class_name", "static", "func",
		"true", "false", "null", "self"
	};
	return keywords;
}

bool is_keyword(const std::string &p_word) {
	static const std::set<std::string> table(get_keywords().begin(), get_keywords().end());
	return table.count(p_word) > 0;
}

static bool _ident_start(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (unsigned char)c >= 0x80;
}
static bool _digit(char c) {
	return c >= '0' && c <= '9';
}
static bool _ident_char(char c) {
	return _ident_start(c) || _digit(c);
}

std::vector<Token> tokenize(const std::string &p_source) {
	std::vector<Token> tokens;
	const std::string &src = p_source;
	size_t pos = 0;
	int line = 0;
	size_t line_begin = 0;
	int depth = 0;
	bool at_line_start = true;
	bool space = false;

	auto begin = [&](Token::Kind p_kind) {
		Token token;
		token.kind = p_kind;
		token.line = line;
		token.column = (int)(pos - line_begin);
		token.depth = depth;
		token.space_before = space;
		token.line_start = at_line_start;
		return token;
	};
	auto finish = [&](Token &p_token, size_t p_start) {
		p_token.text = src.substr(p_start, pos - p_start);
		p_token.end_line = line;
		p_token.end_column = (int)(pos - line_begin);
		tokens.push_back(p_token);
		if (p_token.kind != Token::COMMENT) {
			at_line_start = false;
		}
		space = false;
	};

	while (pos < src.size()) {
		const char c = src[pos];
		if (c == ' ' || c == '\t' || c == '\r') {
			space = true;
			pos++;
			continue;
		}
		if (c == '\n') {
			pos++;
			line++;
			line_begin = pos;
			if (depth == 0) {
				at_line_start = true;
			}
			space = false;
			continue;
		}
		if (c == '\\' && pos + 1 < src.size() && (src[pos + 1] == '\n' || src[pos + 1] == '\r')) {
			// Suite de ligne : la ligne suivante continue celle-ci.
			pos++;
			while (pos < src.size() && src[pos] != '\n') {
				pos++;
			}
			if (pos < src.size()) {
				pos++;
				line++;
				line_begin = pos;
			}
			space = true;
			continue;
		}
		if (c == '#') {
			Token token = begin(Token::COMMENT);
			const size_t start = pos;
			while (pos < src.size() && src[pos] != '\n') {
				pos++;
			}
			size_t end = pos;
			while (end > start && (src[end - 1] == '\r' || src[end - 1] == ' ' || src[end - 1] == '\t')) {
				end--;
			}
			const size_t keep = pos;
			pos = end;
			finish(token, start);
			pos = keep;
			continue;
		}
		auto read_string = [&]() {
			const char quote = src[pos];
			pos++;
			while (pos < src.size() && src[pos] != quote) {
				if (src[pos] == '\\' && pos + 1 < src.size()) {
					pos++;
				}
				if (src[pos] == '\n') {
					line++;
					line_begin = pos + 1;
				}
				pos++;
			}
			if (pos < src.size()) {
				pos++; // guillemet fermant
			}
		};
		if (c == '"' || c == '\'') {
			Token token = begin(Token::STRING);
			const size_t start = pos;
			read_string();
			finish(token, start);
			continue;
		}
		const bool number_dot = c == '.' && pos + 1 < src.size() && _digit(src[pos + 1]) && (tokens.empty() || at_line_start || tokens.back().kind == Token::SYMBOL);
		if (_digit(c) || number_dot) {
			Token token = begin(Token::NUMBER);
			const size_t start = pos;
			const bool hex = c == '0' && pos + 1 < src.size() && (src[pos + 1] == 'x' || src[pos + 1] == 'X');
			bool dot = false;
			while (pos < src.size()) {
				const char d = src[pos];
				if (_digit(d) || d == '_' || (d >= 'a' && d <= 'z') || (d >= 'A' && d <= 'Z')) {
					pos++;
					// Exposant signé : 1e-5
					if (!hex && (d == 'e' || d == 'E') && pos + 1 < src.size() && (src[pos] == '+' || src[pos] == '-') && _digit(src[pos + 1])) {
						pos++;
					}
				} else if (d == '.' && !dot && !hex && pos + 1 < src.size() && _digit(src[pos + 1])) {
					dot = true;
					pos++;
				} else if (d == '.' && !dot && !hex && (pos + 1 >= src.size() || !_ident_start(src[pos + 1])) && !(pos + 1 < src.size() && src[pos + 1] == '.')) {
					dot = true; // « 1. »
					pos++;
				} else {
					break;
				}
			}
			finish(token, start);
			continue;
		}
		if (_ident_start(c)) {
			Token token = begin(Token::IDENT);
			const size_t start = pos;
			while (pos < src.size() && _ident_char(src[pos])) {
				pos++;
			}
			finish(token, start);
			continue;
		}
		if (c == '@') {
			Token token = begin(Token::ANNOTATION);
			const size_t start = pos;
			pos++;
			while (pos < src.size() && _ident_char(src[pos])) {
				pos++;
			}
			finish(token, start);
			continue;
		}
		if (c == '$') {
			Token token = begin(Token::NODEPATH);
			const size_t start = pos;
			pos++;
			if (pos < src.size() && (src[pos] == '"' || src[pos] == '\'')) {
				read_string();
			} else {
				while (pos < src.size() && (_ident_char(src[pos]) || src[pos] == '/' || (src[pos] == '.' && pos + 1 < src.size() && src[pos + 1] == '.') || (src[pos] == '.' && pos > start + 1 && src[pos - 1] == '.'))) {
					pos++;
				}
			}
			finish(token, start);
			continue;
		}
		static const char *two_chars[] = { "==", "!=", "<=", ">=", "+=", "-=", "*=", "/=", "%=", "->", "&&", "||", "<<", ">>", ":=", "**" };
		bool matched = false;
		for (const char *symbol : two_chars) {
			if (src.compare(pos, 2, symbol) == 0) {
				Token token = begin(Token::SYMBOL);
				const size_t start = pos;
				pos += 2;
				finish(token, start);
				matched = true;
				break;
			}
		}
		if (matched) {
			continue;
		}
		{
			if (c == ')' || c == ']' || c == '}') {
				depth = std::max(0, depth - 1);
			}
			Token token = begin(Token::SYMBOL);
			const size_t start = pos;
			pos++;
			finish(token, start);
			if (c == '(' || c == '[' || c == '{') {
				depth++;
			}
		}
	}
	return tokens;
}

// ---------------------------------------------------------------------------
// Mise en forme
// ---------------------------------------------------------------------------
namespace {

bool is_symbol(const Token &p_token, const char *p_text) {
	return p_token.kind == Token::SYMBOL && p_token.text == p_text;
}
bool is_word(const Token &p_token, const char *p_text) {
	return p_token.kind == Token::IDENT && p_token.text == p_text;
}
bool is_opener(const Token &p_token) {
	return p_token.kind == Token::SYMBOL && (p_token.text == "(" || p_token.text == "[" || p_token.text == "{");
}
bool is_closer(const Token &p_token) {
	return p_token.kind == Token::SYMBOL && (p_token.text == ")" || p_token.text == "]" || p_token.text == "}");
}
bool is_value_keyword(const std::string &p_word) {
	return p_word == "true" || p_word == "false" || p_word == "null" || p_word == "self" || p_word == "pass" || p_word == "break" || p_word == "continue";
}

// Le signe à l'indice p_index est-il un opérateur à un seul opérande (-x, !x) ?
bool is_unary(const std::vector<Token> &p_tokens, size_t p_index) {
	const Token &token = p_tokens[p_index];
	if (token.kind != Token::SYMBOL) {
		return false;
	}
	if (token.text == "!" || token.text == "~") {
		return true;
	}
	if (token.text != "-" && token.text != "+") {
		return false;
	}
	if (p_index == 0 || token.line_start) {
		return true;
	}
	const Token &previous = p_tokens[p_index - 1];
	if (previous.kind == Token::SYMBOL) {
		return !is_closer(previous);
	}
	if (previous.kind == Token::IDENT) {
		return is_keyword(previous.text) && !is_value_keyword(previous.text);
	}
	return false;
}

// Espace entre deux mots voisins de la même ligne.
std::string spacing(const std::vector<Token> &p_tokens, size_t p_index) {
	const Token &a = p_tokens[p_index - 1];
	const Token &b = p_tokens[p_index];
	const std::string keep = b.space_before ? " " : "";
	if (b.kind == Token::COMMENT) {
		return "  ";
	}
	if (is_unary(p_tokens, p_index - 1)) {
		return "";
	}
	const bool b_operand = b.kind != Token::SYMBOL || is_unary(p_tokens, p_index);
	const bool a_word = a.kind != Token::SYMBOL;

	if (is_symbol(a, "{") || is_symbol(b, "}")) {
		return (is_symbol(a, "{") && is_symbol(b, "}")) ? "" : keep; // { A, B } ou {"a": 1} : au choix
	}
	if (is_closer(b)) {
		return "";
	}
	if (!b_operand && (b.text == "," || b.text == ":" || b.text == ";" || b.text == ".")) {
		return "";
	}
	if (a.kind == Token::SYMBOL) {
		if (a.text == "(" || a.text == "[" || a.text == ".") {
			return "";
		}
		if (a.text == "," || a.text == ":" || a.text == ";") {
			return " ";
		}
		if (is_closer(a)) {
			if (!b_operand && (b.text == "(" || b.text == "[")) {
				return ""; // f(x)(y), a[0][1]
			}
			return " ";
		}
		return " "; // après un opérateur à deux opérandes
	}
	if (a_word) {
		if (b_operand) {
			return " ";
		}
		const bool keyword = a.kind == Token::IDENT && is_keyword(a.text) && a.text != "self" && a.text != "func";
		if (b.text == "(" || b.text == "[") {
			return keyword ? " " : "";
		}
		return " "; // opérateur à deux opérandes, accolade
	}
	return keep;
}

std::string format_comment(const std::string &p_text) {
	if (p_text.size() < 2) {
		return p_text;
	}
	const char next = p_text[1];
	if (_ident_char(next) || next == '"' || next == '\'' || next == '(' || next == '[' || next == '$' || next == '@') {
		return "# " + p_text.substr(1);
	}
	return p_text;
}

struct Options {
	bool spacing = true; // espaces entre les mots, commentaires
	bool blank_lines = true;
};

struct OutLine {
	std::string text;
	bool blank = false;
	bool raw = false; // intérieur d'une chaîne sur plusieurs lignes : à ne jamais toucher
	int level = 0;
	bool top_function = false;
	bool attachable = false; // commentaire ou annotation seule, au niveau 0
};

std::string format_impl(const std::string &p_source, const Options &p_options) {
	const std::vector<std::string> lines = split_lines(p_source);
	const std::string source = join_lines(lines);
	const std::vector<Token> tokens = tokenize(source);

	const int count = (int)lines.size();
	std::vector<std::vector<size_t>> by_line(count);
	std::vector<bool> inside(count, false); // la ligne commence à l'intérieur d'une chaîne
	std::vector<bool> multi(count, false); // la ligne porte le début d'une chaîne sur plusieurs lignes
	for (size_t i = 0; i < tokens.size(); i++) {
		const Token &token = tokens[i];
		if (token.line < count) {
			by_line[token.line].push_back(i);
		}
		if (token.end_line > token.line) {
			multi[token.line] = true;
			for (int l = token.line + 1; l <= token.end_line && l < count; l++) {
				inside[l] = true;
			}
		}
	}
	auto column_of = [&](int p_line, int p_byte) {
		int column = 0;
		for (int i = 0; i < p_byte && i < (int)lines[p_line].size(); i++) {
			column += lines[p_line][i] == '\t' ? 4 : 1;
		}
		return column;
	};

	std::vector<OutLine> out;
	std::vector<int> indents = { 0 };
	int base_level = 0;
	for (int l = 0; l < count; l++) {
		OutLine entry;
		if (inside[l]) {
			entry.text = lines[l];
			entry.raw = true;
			out.push_back(entry);
			continue;
		}
		const std::vector<size_t> &list = by_line[l];
		if (list.empty()) {
			entry.blank = true;
			out.push_back(entry);
			continue;
		}
		const Token &first = tokens[list[0]];
		const int column = column_of(l, first.column);
		int level = 0;
		if (first.kind == Token::COMMENT && first.depth == 0 && first.line_start) {
			// Ligne de commentaire : alignée sur le code qui la suit.
			int next_column = -1;
			for (size_t i = list[0] + 1; i < tokens.size(); i++) {
				if (tokens[i].kind != Token::COMMENT && tokens[i].line_start) {
					next_column = column_of(tokens[i].line, tokens[i].column);
					break;
				}
			}
			if (column > indents.back()) {
				level = next_column > indents.back() ? (int)indents.size() : (int)indents.size() - 1;
			} else {
				level = 0;
				for (int i = 0; i < (int)indents.size(); i++) {
					if (indents[i] <= column) {
						level = i;
					}
				}
			}
		} else if (first.line_start && first.kind != Token::COMMENT) {
			if (column > indents.back()) {
				indents.push_back(column);
			} else {
				while (indents.size() > 1 && column < indents.back()) {
					indents.pop_back();
				}
				if (column > indents.back()) {
					indents.push_back(column); // indentation incohérente : laissée plus profonde
				}
			}
			level = (int)indents.size() - 1;
			base_level = level;
		} else if (first.depth > 0 || is_closer(first)) {
			level = base_level + first.depth; // suite entre parenthèses
		} else {
			level = base_level + 2; // suite après « \ »
		}
		entry.level = level;
		std::string body;
		if (multi[l] || !p_options.spacing) {
			body = lines[l].substr(first.column);
			while (!multi[l] && !body.empty() && (body.back() == ' ' || body.back() == '\t')) {
				body.pop_back();
			}
		} else {
			for (size_t i = 0; i < list.size(); i++) {
				const Token &token = tokens[list[i]];
				if (i > 0) {
					body += spacing(tokens, list[i]);
				}
				body += token.kind == Token::COMMENT ? format_comment(token.text) : token.text;
			}
			// Suite de ligne « \ » : elle n'est pas un mot, on la remet en fin de ligne.
			std::string tail = lines[l];
			while (!tail.empty() && (tail.back() == ' ' || tail.back() == '\t')) {
				tail.pop_back();
			}
			if (!tail.empty() && tail.back() == '\\' && tokens[list.back()].kind != Token::COMMENT) {
				body += " \\";
			}
		}
		entry.text = std::string(level, '\t') + body;
		if (level == 0 && first.line_start) {
			entry.top_function = is_word(first, "func") || (is_word(first, "static") && list.size() > 1 && is_word(tokens[list[1]], "func"));
			entry.attachable = first.kind == Token::COMMENT || (first.kind == Token::ANNOTATION && tokens[list.back()].kind != Token::IDENT && list.size() <= 4 && !entry.top_function);
			if (first.kind == Token::ANNOTATION) {
				// « @export var x » sur une ligne : pas une annotation seule.
				bool declares = false;
				for (size_t index : list) {
					if (is_word(tokens[index], "var") || is_word(tokens[index], "func") || is_word(tokens[index], "const")) {
						declares = true;
					}
				}
				entry.attachable = !declares;
			}
		}
		out.push_back(entry);
	}

	if (p_options.blank_lines) {
		// 1. Lignes vides en trop.
		std::vector<OutLine> kept;
		int blanks = 0;
		for (size_t i = 0; i < out.size(); i++) {
			if (!out[i].blank) {
				blanks = 0;
				kept.push_back(out[i]);
				continue;
			}
			int next_level = 0;
			bool found = false;
			for (size_t j = i + 1; j < out.size(); j++) {
				if (!out[j].blank) {
					next_level = out[j].raw ? 1 : out[j].level;
					found = true;
					break;
				}
			}
			if (!found || kept.empty()) {
				continue; // début et fin de fichier
			}
			blanks++;
			if (blanks <= (next_level > 0 ? 1 : 2)) {
				kept.push_back(out[i]);
			}
		}
		// 2. Deux lignes vides avant chaque fonction du premier niveau.
		std::vector<OutLine> spaced;
		for (size_t i = 0; i < kept.size(); i++) {
			if (kept[i].top_function) {
				size_t start = spaced.size();
				while (start > 0 && spaced[start - 1].attachable && !spaced[start - 1].blank) {
					start--;
				}
				size_t before = start;
				while (before > 0 && spaced[before - 1].blank) {
					before--;
				}
				if (before > 0) {
					std::vector<OutLine> attached(spaced.begin() + start, spaced.end());
					spaced.resize(before);
					OutLine blank;
					blank.blank = true;
					spaced.push_back(blank);
					spaced.push_back(blank);
					spaced.insert(spaced.end(), attached.begin(), attached.end());
				}
			}
			spaced.push_back(kept[i]);
		}
		out = spaced;
	}

	std::string result;
	for (size_t i = 0; i < out.size(); i++) {
		result += out[i].text;
		if (i + 1 < out.size()) {
			result += '\n';
		}
	}
	if (p_options.blank_lines) {
		while (!result.empty() && (result.back() == '\n' || result.back() == ' ' || result.back() == '\t')) {
			result.pop_back();
		}
		if (!result.empty()) {
			result += '\n';
		}
	}
	return result;
}

// Deux textes ont-ils les mêmes mots, dans le même ordre ?
bool same_tokens(const std::string &p_a, const std::string &p_b) {
	const std::vector<Token> a = tokenize(join_lines(split_lines(p_a)));
	const std::vector<Token> b = tokenize(p_b);
	if (a.size() != b.size()) {
		return false;
	}
	for (size_t i = 0; i < a.size(); i++) {
		if (a[i].kind != b[i].kind) {
			return false;
		}
		if (a[i].kind == Token::COMMENT) {
			if (format_comment(a[i].text) != format_comment(b[i].text)) {
				return false;
			}
		} else if (a[i].text != b[i].text) {
			return false;
		}
		if (a[i].line_start != b[i].line_start) {
			return false;
		}
	}
	return true;
}

bool parses(const std::string &p_source) {
	MXParseResult result;
	MexScriptParser::parse(p_source, result);
	return !result.has_error;
}

} // namespace

FormatResult format_mexscript(const std::string &p_source) {
	FormatResult result;
	result.text = p_source;
	const std::string formatted = format_impl(p_source, Options());
	if (!same_tokens(p_source, formatted)) {
		result.ok = false;
		result.message = "Mise en forme abandonnée : le script n'a pas pu être relu à l'identique.";
		return result;
	}
	if (parses(p_source) && !parses(formatted)) {
		result.ok = false;
		result.message = "Mise en forme abandonnée : le script mis en forme ne se compilerait plus.";
		return result;
	}
	result.text = formatted;
	result.changed = formatted != p_source;
	return result;
}

std::string reindent_mexscript(const std::string &p_source) {
	Options options;
	options.spacing = false;
	options.blank_lines = false;
	const std::string formatted = format_impl(p_source, options);
	return same_tokens(p_source, formatted) ? formatted : p_source;
}

std::string tidy_text(const std::string &p_source) {
	std::vector<std::string> lines = split_lines(p_source);
	for (std::string &line : lines) {
		while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) {
			line.pop_back();
		}
	}
	while (!lines.empty() && lines.back().empty()) {
		lines.pop_back();
	}
	if (lines.empty()) {
		return "";
	}
	return join_lines(lines) + "\n";
}

// ---------------------------------------------------------------------------
// Connaissance du moteur : classes, méthodes, fonctions intégrées
// ---------------------------------------------------------------------------
namespace {

// Ce que le script déclare lui-même.
struct Symbols {
	std::string extends = "Node";
	std::vector<std::string> functions;
	std::vector<std::string> variables; // variables, constantes, paramètres, signaux, énumérations
	std::map<std::string, std::string> types; // nom de variable -> classe, quand elle est écrite
	std::map<std::string, std::string> node_paths; // nom de variable -> chemin de nœud ($Sprite)
};

std::function<String(const std::string &)> node_type_resolver;

// « $Corps/Sprite », « $"Mon nœud" » -> chemin sans le dollar ni les guillemets.
std::string node_path_of(const std::string &p_token) {
	std::string path = p_token.size() > 0 && p_token[0] == '$' ? p_token.substr(1) : p_token;
	if (path.size() >= 2 && (path[0] == '"' || path[0] == '\'') && path.back() == path[0]) {
		path = path.substr(1, path.size() - 2);
	}
	return path;
}

// Classe du nœud désigné par un chemin, si l'éditeur sait la donner.
String node_type(const std::string &p_path) {
	if (!node_type_resolver || p_path.empty()) {
		return String();
	}
	const String type = node_type_resolver(p_path);
	return ClassDB::class_exists(type) ? type : String();
}

Symbols collect_symbols(const std::vector<Token> &p_tokens) {
	Symbols symbols;
	std::set<std::string> functions, variables;
	for (size_t i = 0; i < p_tokens.size(); i++) {
		const Token &token = p_tokens[i];
		if (token.kind != Token::IDENT) {
			continue;
		}
		const Token *next = i + 1 < p_tokens.size() ? &p_tokens[i + 1] : nullptr;
		const Token *after = i + 2 < p_tokens.size() ? &p_tokens[i + 2] : nullptr;
		if (token.text == "extends" && next && (next->kind == Token::IDENT || next->kind == Token::STRING)) {
			symbols.extends = next->text;
		} else if (token.text == "func" && next && next->kind == Token::IDENT) {
			functions.insert(next->text);
		} else if ((token.text == "var" || token.text == "const" || token.text == "signal" || token.text == "enum" || token.text == "for" || token.text == "class_name") && next && next->kind == Token::IDENT) {
			variables.insert(next->text);
			// var nom: Classe   |   var nom = Classe.new()
			if (after && is_symbol(*after, ":") && i + 3 < p_tokens.size() && p_tokens[i + 3].kind == Token::IDENT) {
				symbols.types[next->text] = p_tokens[i + 3].text;
			} else if (after && (is_symbol(*after, "=") || is_symbol(*after, ":=")) && i + 5 < p_tokens.size() && p_tokens[i + 3].kind == Token::IDENT && is_symbol(p_tokens[i + 4], ".") && is_word(p_tokens[i + 5], "new")) {
				symbols.types[next->text] = p_tokens[i + 3].text;
			} else if (after && (is_symbol(*after, "=") || is_symbol(*after, ":=")) && i + 3 < p_tokens.size() && p_tokens[i + 3].kind == Token::NODEPATH) {
				// var nom = $Chemin
				symbols.node_paths[next->text] = node_path_of(p_tokens[i + 3].text);
			} else if (after && (is_symbol(*after, "=") || is_symbol(*after, ":=")) && i + 5 < p_tokens.size() && is_word(p_tokens[i + 3], "get_node") && is_symbol(p_tokens[i + 4], "(") && p_tokens[i + 5].kind == Token::STRING) {
				// var nom = get_node("Chemin")
				symbols.node_paths[next->text] = node_path_of(p_tokens[i + 5].text);
			}
		} else if (!is_keyword(token.text) && token.depth > 0 && i > 0 && (is_symbol(p_tokens[i - 1], "(") || is_symbol(p_tokens[i - 1], ",")) && next && (is_symbol(*next, ":") || is_symbol(*next, ",") || is_symbol(*next, ")") || is_symbol(*next, "="))) {
			// Paramètre possible d'une fonction : func f(a, b: int, c = 1)
			size_t j = i;
			int depth = 0;
			bool in_function = false;
			while (j > 0) {
				j--;
				if (is_closer(p_tokens[j])) {
					depth++;
				} else if (is_opener(p_tokens[j])) {
					if (depth == 0) {
						in_function = j > 0 && (is_word(p_tokens[j - 1], "func") || (j > 1 && is_word(p_tokens[j - 2], "func")));
						break;
					}
					depth--;
				}
			}
			if (in_function) {
				variables.insert(token.text);
				if (is_symbol(*next, ":") && after && after->kind == Token::IDENT) {
					symbols.types[token.text] = after->text;
				}
			}
		} else if (!is_keyword(token.text) && token.line_start && next && (is_symbol(*next, "=") || is_symbol(*next, ":="))) {
			variables.insert(token.text);
		}
	}
	symbols.functions.assign(functions.begin(), functions.end());
	symbols.variables.assign(variables.begin(), variables.end());
	return symbols;
}

struct Member {
	std::string name;
	Completion::Kind kind;
	std::string owner;
	std::string detail;
};

void class_members(const String &p_class, std::vector<Member> &r_members) {
	ClassInfo *info = ClassDB::get_class_info(p_class);
	while (info) {
		for (const auto &entry : info->methods) {
			if (entry.first.empty() || entry.first[0] == '_') {
				continue;
			}
			const MethodBind *bind = entry.second;
			const std::string detail = "(" + std::string(bind ? bind->get_signature() : String()) + ")";
			r_members.push_back({ entry.first, Completion::KIND_METHOD, info->name, detail });
		}
		for (const PropertyInfo &property : info->property_list) {
			if (property.name.empty() || (property.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_CATEGORY))) {
				continue;
			}
			r_members.push_back({ property.name, Completion::KIND_PROPERTY, info->name, Variant::get_type_name(property.type) });
		}
		for (const MethodInfo &signal : info->signals) {
			r_members.push_back({ signal.name, Completion::KIND_SIGNAL, info->name, "" });
		}
		for (const auto &entry : info->constants) {
			r_members.push_back({ entry.first, Completion::KIND_CONSTANT, info->name, std::string(itos(entry.second)) });
		}
		info = info->parent_ptr;
	}
}

bool is_singleton(const std::string &p_name) {
	return Engine::get_singleton() && Engine::get_singleton()->has_singleton(p_name);
}

String singleton_class(const std::string &p_name) {
	if (!is_singleton(p_name)) {
		return "";
	}
	Object *object = Engine::get_singleton()->get_singleton_object(p_name);
	return object ? object->get_class() : String();
}

const std::vector<std::string> &all_classes() {
	static std::vector<std::string> classes;
	std::vector<String> list;
	ClassDB::get_class_list(&list);
	if (list.size() != classes.size()) {
		classes.assign(list.begin(), list.end());
	}
	return classes;
}

const std::vector<std::string> &all_builtins() {
	static std::vector<std::string> names;
	if (names.empty()) {
		std::vector<String> list;
		mexscript_get_builtin_names(&list);
		names.assign(list.begin(), list.end());
	}
	return names;
}

// Fonctions appelées par le moteur, proposées après « func ».
struct VirtualMethod {
	const char *name;
	const char *arguments;
	const char *base; // classe de base requise
	const char *help;
};
const VirtualMethod VIRTUALS[] = {
	{ "_ready", "", "Node", "appelée une fois, quand le nœud et ses enfants sont prêts" },
	{ "_process", "delta", "Node", "appelée à chaque image ; delta : secondes écoulées" },
	{ "_physics_process", "delta", "Node", "appelée à pas fixe, pour la physique et les déplacements" },
	{ "_input", "event", "Node", "appelée pour chaque événement d'entrée" },
	{ "_unhandled_input", "event", "Node", "appelée pour les entrées que l'interface n'a pas utilisées" },
	{ "_enter_tree", "", "Node", "appelée quand le nœud entre dans la scène" },
	{ "_exit_tree", "", "Node", "appelée quand le nœud quitte la scène" },
	{ "_draw", "", "CanvasItem", "appelée pour dessiner le nœud (draw_line, draw_rect...)" },
};

} // namespace

// ---------------------------------------------------------------------------
// Vérification
// ---------------------------------------------------------------------------
namespace {

Edit replace_token(const Token &p_token, const std::string &p_text) {
	Edit edit;
	edit.line = p_token.line;
	edit.column_start = p_token.column;
	edit.column_end = p_token.end_column;
	edit.text = p_text;
	return edit;
}

Diagnostic at_token(const Token &p_token, Diagnostic::Severity p_severity, const String &p_message) {
	Diagnostic diagnostic;
	diagnostic.severity = p_severity;
	diagnostic.line = p_token.line;
	diagnostic.column_start = p_token.column;
	diagnostic.column_end = p_token.end_line == p_token.line ? p_token.end_column : p_token.column + 1;
	diagnostic.message = p_message;
	return diagnostic;
}

Fix simple_fix(const String &p_label, const Edit &p_edit, bool p_safe) {
	Fix fix;
	fix.label = p_label;
	fix.edits.push_back(p_edit);
	fix.safe = p_safe;
	return fix;
}

} // namespace

// p_masked : deuxième passe, sur un texte dont les accolades de blocs ont été masquées ; seules
// les règles par ligne s'appliquent (l'indentation et la compilation n'y ont pas de sens).
static std::vector<Diagnostic> _check_mexscript(const std::string &p_source, bool p_masked) {
	std::vector<Diagnostic> diagnostics;
	const std::vector<std::string> lines = split_lines(p_source);
	const std::string source = join_lines(lines);
	const std::vector<Token> all = tokenize(source);
	// Les commentaires ne comptent pas pour les règles.
	std::vector<Token> tokens;
	for (const Token &token : all) {
		if (token.kind != Token::COMMENT) {
			tokens.push_back(token);
		}
	}
	const Symbols symbols = collect_symbols(tokens);
	const std::set<std::string> declared_functions(symbols.functions.begin(), symbols.functions.end());
	const std::set<std::string> declared_variables(symbols.variables.begin(), symbols.variables.end());

	// --- Indentation avec des espaces ---
	for (const Token &token : all) {
		if (p_masked) {
			break;
		}
		if (!token.line_start || token.kind == Token::COMMENT || token.line >= (int)lines.size()) {
			continue;
		}
		const std::string indent = lines[token.line].substr(0, token.column);
		if (indent.find(' ') != std::string::npos) {
			Diagnostic diagnostic;
			diagnostic.severity = Diagnostic::SEVERITY_INFO;
			diagnostic.line = token.line;
			diagnostic.column_start = 0;
			diagnostic.column_end = token.column;
			diagnostic.message = "Indentation avec des espaces : MexScript s'écrit avec des tabulations.";
			Fix fix;
			fix.label = "Convertir l'indentation du fichier en tabulations";
			fix.action = Fix::REINDENT;
			fix.safe = true;
			diagnostic.fixes.push_back(fix);
			diagnostics.push_back(diagnostic);
			break; // une seule fois pour le fichier
		}
	}

	// --- Blocs entre accolades, comme en C ou en JavaScript ---
	// « if x { ... } » : les lignes entre accolades ne sont plus des instructions séparées pour
	// l'analyse. On signale donc les accolades, puis on vérifie le reste sur une copie où elles
	// sont masquées, à lignes et colonnes identiques : les autres fautes restent visibles et
	// leurs corrections s'appliquent telles quelles au texte d'origine.
	{
		auto block_keyword = [](const Token &p_token) {
			static const char *words[] = { "if", "elif", "else", "for", "while", "match", "func", "static", "function", "def", "elseif" };
			for (const char *word : words) {
				if (is_word(p_token, word)) {
					return true;
				}
			}
			return false;
		};
		std::vector<Diagnostic> braces;
		std::vector<int> stack; // pour chaque accolade ouverte : indice de son problème, ou -1
		for (size_t i = 0; i < tokens.size(); i++) {
			const Token &token = tokens[i];
			if (is_symbol(token, "{")) {
				// Premier et dernier mot de la ligne où se trouve l'accolade.
				size_t line_first = i;
				while (line_first > 0 && tokens[line_first - 1].end_line == token.line) {
					line_first--;
				}
				const bool last_on_line = i + 1 >= tokens.size() || tokens[i + 1].line != token.line;
				size_t keyword = line_first;
				if (is_symbol(tokens[keyword], "}") && keyword + 1 < i) {
					keyword++; // « } else { »
				}
				const bool block = last_on_line && keyword < i && block_keyword(tokens[keyword]);
				stack.push_back(block ? (int)braces.size() : -1);
				if (block) {
					Diagnostic diagnostic = at_token(token, Diagnostic::SEVERITY_ERROR, "« { » n'ouvre pas un bloc en MexScript : la ligne se termine par « : » et le bloc est indenté.");
					Edit edit;
					edit.line = token.line;
					edit.column_start = tokens[i - 1].end_line == token.line ? tokens[i - 1].end_column : token.column;
					edit.column_end = token.end_column;
					edit.text = ":";
					diagnostic.fixes.push_back(simple_fix("Remplacer « { » par « : » et retirer « } »", edit, true));
					braces.push_back(diagnostic);
				}
			} else if (is_symbol(token, "}")) {
				const int opener = stack.empty() ? -1 : stack.back();
				if (!stack.empty()) {
					stack.pop_back();
				}
				if (opener >= 0) {
					// L'accolade fermante part avec son accolade ouvrante, en une seule correction.
					const bool alone = (i == 0 || tokens[i - 1].end_line != token.line) && (i + 1 >= tokens.size() || tokens[i + 1].line != token.line);
					Edit edit = replace_token(token, "");
					if (alone) {
						edit.delete_line = true;
					} else if (i + 1 < tokens.size() && tokens[i + 1].line == token.line) {
						edit.column_end = tokens[i + 1].column; // « } else » : l'espace part avec l'accolade
					}
					braces[opener].fixes[0].edits.push_back(edit);
				}
			}
		}
		if (!braces.empty()) {
			diagnostics.insert(diagnostics.end(), braces.begin(), braces.end());
			if (!p_masked) {
				std::vector<std::string> masked = lines;
				for (const Diagnostic &brace : braces) {
					for (const Edit &edit : brace.fixes[0].edits) {
						if (edit.line < 0 || edit.line >= (int)masked.size()) {
							continue;
						}
						std::string &line = masked[edit.line];
						const int from = std::clamp(edit.column_start, 0, (int)line.size());
						const int to = std::clamp(edit.column_end, from, (int)line.size());
						std::string replacement((size_t)(to - from), ' ');
						if (!edit.text.empty() && !replacement.empty()) {
							replacement[0] = edit.text[0]; // « { » devient « : »
						}
						line = line.substr(0, from) + replacement + line.substr(to);
					}
				}
				const std::vector<Diagnostic> others = _check_mexscript(join_lines(masked), true);
				diagnostics.insert(diagnostics.end(), others.begin(), others.end());
			}
			std::stable_sort(diagnostics.begin(), diagnostics.end(), [](const Diagnostic &a, const Diagnostic &b) {
				return a.line != b.line ? a.line < b.line : a.column_start < b.column_start;
			});
			return diagnostics;
		}
	}

	// --- Règles par ligne logique ---
	size_t start = 0;
	while (start < tokens.size()) {
		size_t end = start + 1;
		while (end < tokens.size() && !tokens[end].line_start) {
			end++;
		}
		const Token &first = tokens[start];
		const Token &last = tokens[end - 1];
		const size_t length = end - start;
		const Token *second = length > 1 ? &tokens[start + 1] : nullptr;
		// Parenthèses équilibrées sur la ligne logique ?
		int balance = 0;
		for (size_t i = start; i < end; i++) {
			balance += is_opener(tokens[i]) ? 1 : (is_closer(tokens[i]) ? -1 : 0);
		}

		// Mots d'autres langages, en début d'instruction.
		if (first.kind == Token::IDENT && second && second->kind == Token::IDENT && !declared_variables.count(first.text)) {
			if (first.text == "function" || first.text == "def" || first.text == "fn" || first.text == "fun") {
				Diagnostic diagnostic = at_token(first, Diagnostic::SEVERITY_ERROR, "« " + first.text + " » n'existe pas en MexScript : une fonction se déclare avec « func ».");
				diagnostic.fixes.push_back(simple_fix("Remplacer par « func »", replace_token(first, "func"), true));
				diagnostics.push_back(diagnostic);
			} else if ((first.text == "let" || first.text == "local" || first.text == "dim" || first.text == "auto") && length >= 2 && (length == 2 || is_symbol(tokens[start + 2], "=") || is_symbol(tokens[start + 2], ":"))) {
				Diagnostic diagnostic = at_token(first, Diagnostic::SEVERITY_ERROR, "« " + first.text + " » n'existe pas en MexScript : une variable se déclare avec « var ».");
				diagnostic.fixes.push_back(simple_fix("Remplacer par « var »", replace_token(first, "var"), true));
				diagnostics.push_back(diagnostic);
			}
		}
		if (is_word(first, "elseif") || is_word(first, "elsif")) {
			Diagnostic diagnostic = at_token(first, Diagnostic::SEVERITY_ERROR, "« " + first.text + " » s'écrit « elif » en MexScript.");
			diagnostic.fixes.push_back(simple_fix("Remplacer par « elif »", replace_token(first, "elif"), true));
			diagnostics.push_back(diagnostic);
		}
		if (is_word(first, "else") && second && is_word(*second, "if") && second->line == first.line) {
			Diagnostic diagnostic = at_token(first, Diagnostic::SEVERITY_ERROR, "« else if » s'écrit « elif » en MexScript.");
			diagnostic.column_end = second->end_column;
			Edit edit = replace_token(first, "elif");
			edit.column_end = second->end_column;
			diagnostic.fixes.push_back(simple_fix("Remplacer par « elif »", edit, true));
			diagnostics.push_back(diagnostic);
		}
		// Accolade fermante ou « end » seuls sur une ligne : blocs d'un autre langage.
		if (length == 1 && (is_symbol(first, "}") || is_word(first, "end") || is_word(first, "endif") || is_word(first, "endfunction") || is_word(first, "endwhile") || is_word(first, "endfor")) && !declared_variables.count(first.text)) {
			Diagnostic diagnostic = at_token(first, Diagnostic::SEVERITY_ERROR, "« " + first.text + " » est inutile : en MexScript, un bloc se termine quand l'indentation revient en arrière.");
			Edit edit;
			edit.line = first.line;
			edit.delete_line = true;
			diagnostic.fixes.push_back(simple_fix("Supprimer cette ligne", edit, is_symbol(first, "}")));
			diagnostics.push_back(diagnostic);
		}

		// Ligne qui ouvre un bloc : elle doit se terminer par « : ».
		const bool opens_block = is_word(first, "if") || is_word(first, "elif") || is_word(first, "else") || is_word(first, "for") || is_word(first, "while") || is_word(first, "match") || is_word(first, "func") || (is_word(first, "static") && second && is_word(*second, "func")) || is_word(first, "function") || is_word(first, "def") || is_word(first, "elseif");
		if (opens_block && balance == 0) {
			bool colon = false;
			for (size_t i = start; i < end; i++) {
				if (is_symbol(tokens[i], ":") && tokens[i].depth == 0) {
					colon = true;
				}
			}
			if (!colon) {
				Diagnostic diagnostic = at_token(last, Diagnostic::SEVERITY_ERROR, "Il manque « : » à la fin de la ligne « " + first.text + " ».");
				Edit edit;
				edit.line = last.end_line;
				const bool foreign = length > 1 && (is_symbol(last, "{") || is_word(last, "then") || is_word(last, "do"));
				if (foreign) {
					// if x {   ->   if x:
					const Token &previous = tokens[end - 2];
					edit.column_start = previous.end_line == last.line ? previous.end_column : last.column;
					edit.column_end = last.end_column;
					edit.text = ":";
					diagnostic.message = "« " + last.text + " » n'ouvre pas un bloc en MexScript : la ligne se termine par « : ».";
					diagnostic.fixes.push_back(simple_fix("Remplacer « " + last.text + " » par « : »", edit, true));
				} else {
					edit.column_start = edit.column_end = last.end_column;
					edit.text = ":";
					diagnostic.column_start = std::max(0, last.end_column - 1);
					diagnostic.column_end = last.end_column;
					diagnostic.fixes.push_back(simple_fix("Ajouter « : »", edit, true));
				}
				diagnostics.push_back(diagnostic);
			}
		}

		// Point-virgule final.
		if (length > 1 && is_symbol(last, ";")) {
			Diagnostic diagnostic = at_token(last, Diagnostic::SEVERITY_INFO, "Point-virgule inutile en fin de ligne.");
			Edit edit = replace_token(last, "");
			const Token &previous = tokens[end - 2];
			if (previous.end_line == last.line) {
				edit.column_start = previous.end_column;
			}
			diagnostic.fixes.push_back(simple_fix("Supprimer le point-virgule", edit, true));
			diagnostics.push_back(diagnostic);
		}
		// i++ et i--
		if (length == 3 && first.kind == Token::IDENT && tokens[start + 1].kind == Token::SYMBOL && tokens[start + 2].kind == Token::SYMBOL && tokens[start + 1].text == tokens[start + 2].text && (tokens[start + 1].text == "+" || tokens[start + 1].text == "-") && tokens[start + 2].column == tokens[start + 1].end_column) {
			const std::string sign = tokens[start + 1].text;
			Diagnostic diagnostic = at_token(tokens[start + 1], Diagnostic::SEVERITY_ERROR, "« " + sign + sign + " » n'existe pas en MexScript.");
			diagnostic.column_end = tokens[start + 2].end_column;
			Edit edit;
			edit.line = first.line;
			edit.column_start = first.end_column;
			edit.column_end = tokens[start + 2].end_column;
			edit.text = " " + sign + "= 1";
			diagnostic.fixes.push_back(simple_fix("Remplacer par « " + first.text + " " + sign + "= 1 »", edit, true));
			diagnostics.push_back(diagnostic);
		}

		// Règles sur chaque mot de la ligne.
		for (size_t i = start; i < end; i++) {
			const Token &token = tokens[i];
			const Token *previous = i > start ? &tokens[i - 1] : nullptr;
			const Token *next = i + 1 < end ? &tokens[i + 1] : nullptr;
			const bool member = previous && is_symbol(*previous, ".");
			if (token.kind == Token::IDENT && !member && !declared_variables.count(token.text) && !declared_functions.count(token.text)) {
				const char *replacement = nullptr;
				if (token.text == "True" || token.text == "TRUE") {
					replacement = "true";
				} else if (token.text == "False" || token.text == "FALSE") {
					replacement = "false";
				} else if (token.text == "None" || token.text == "nil" || token.text == "NULL" || token.text == "undefined" || token.text == "nullptr") {
					replacement = "null";
				} else if (token.text == "this") {
					replacement = "self";
				}
				if (replacement) {
					Diagnostic diagnostic = at_token(token, Diagnostic::SEVERITY_ERROR, "« " + token.text + " » s'écrit « " + replacement + " » en MexScript.");
					diagnostic.fixes.push_back(simple_fix(String("Remplacer par « ") + replacement + " »", replace_token(token, replacement), true));
					diagnostics.push_back(diagnostic);
					continue;
				}
			}
			// Commentaire écrit « // »
			if (is_symbol(token, "/") && next && is_symbol(*next, "/") && next->column == token.end_column && next->line == token.line) {
				Diagnostic diagnostic = at_token(token, Diagnostic::SEVERITY_ERROR, "« // » n'est pas un commentaire en MexScript : un commentaire commence par « # ».");
				diagnostic.column_end = next->end_column;
				Edit edit = replace_token(token, "#");
				edit.column_end = next->end_column;
				diagnostic.fixes.push_back(simple_fix("Remplacer « // » par « # »", edit, token.line_start));
				diagnostics.push_back(diagnostic);
				break; // la suite de la ligne est le commentaire
			}
			// === et !==
			if ((is_symbol(token, "==") || is_symbol(token, "!=")) && next && is_symbol(*next, "=") && next->column == token.end_column) {
				Diagnostic diagnostic = at_token(token, Diagnostic::SEVERITY_ERROR, "« " + token.text + "= » s'écrit « " + token.text + " » en MexScript.");
				diagnostic.column_end = next->end_column;
				Edit edit = replace_token(token, token.text);
				edit.column_end = next->end_column;
				diagnostic.fixes.push_back(simple_fix("Remplacer par « " + token.text + " »", edit, true));
				diagnostics.push_back(diagnostic);
			}
			if (is_symbol(token, "**")) {
				diagnostics.push_back(at_token(token, Diagnostic::SEVERITY_ERROR, "« ** » n'existe pas en MexScript : utilisez pow(a, b)."));
			}
			// Classe de base mal orthographiée.
			if (is_word(token, "extends") && next && next->kind == Token::IDENT && !ClassDB::class_exists(next->text)) {
				Diagnostic diagnostic = at_token(*next, Diagnostic::SEVERITY_ERROR, "Classe de base inconnue : « " + next->text + " ».");
				const std::string guess = closest_word(next->text, all_classes());
				if (!guess.empty()) {
					diagnostic.message += " Vouliez-vous dire « " + guess + " » ?";
					diagnostic.fixes.push_back(simple_fix("Remplacer par « " + guess + " »", replace_token(*next, guess), false));
				}
				diagnostics.push_back(diagnostic);
			}
			// Appel d'une fonction inconnue qui ressemble à une fonction connue.
			if (token.kind == Token::IDENT && next && is_symbol(*next, "(") && !member && !is_keyword(token.text) && !(previous && is_word(*previous, "func"))) {
				const std::string &name = token.text;
				bool known = declared_functions.count(name) || declared_variables.count(name) || mexscript_find_builtin(name) != nullptr || ClassDB::class_exists(name);
				std::vector<Member> members;
				if (!known) {
					class_members(symbols.extends, members);
					for (const Member &entry : members) {
						if (entry.name == name) {
							known = true;
							break;
						}
					}
				}
				if (!known) {
					std::vector<std::string> candidates = symbols.functions;
					candidates.insert(candidates.end(), all_builtins().begin(), all_builtins().end());
					for (const Member &entry : members) {
						if (entry.kind == Completion::KIND_METHOD) {
							candidates.push_back(entry.name);
						}
					}
					const std::string guess = closest_word(name, candidates);
					if (!guess.empty()) {
						Diagnostic diagnostic = at_token(token, Diagnostic::SEVERITY_WARNING, "Fonction inconnue : « " + name + " ». Vouliez-vous dire « " + guess + " » ?");
						diagnostic.fixes.push_back(simple_fix("Remplacer par « " + guess + " »", replace_token(token, guess), false));
						diagnostics.push_back(diagnostic);
					}
				}
			}
		}
		start = end;
	}

	// --- Erreur du compilateur ---
	MXParseResult parsed;
	if (!p_masked) {
		MexScriptParser::parse(source, parsed);
	}
	if (parsed.has_error) {
		const int line = std::clamp(parsed.error_line - 1, 0, std::max(0, (int)lines.size() - 1));
		bool explained = false;
		for (const Diagnostic &diagnostic : diagnostics) {
			if (diagnostic.severity == Diagnostic::SEVERITY_ERROR && diagnostic.line <= line) {
				explained = true; // une règle plus précise a déjà trouvé la cause
			}
		}
		if (!explained) {
			Diagnostic diagnostic;
			diagnostic.severity = Diagnostic::SEVERITY_ERROR;
			diagnostic.line = line;
			diagnostic.message = parsed.error;
			if (parsed.error.find("Indentation") != String::npos) {
				Fix fix;
				fix.label = "Convertir l'indentation du fichier en tabulations";
				fix.action = Fix::REINDENT;
				diagnostic.fixes.push_back(fix);
			}
			diagnostics.push_back(diagnostic);
		}
	}

	std::stable_sort(diagnostics.begin(), diagnostics.end(), [](const Diagnostic &a, const Diagnostic &b) {
		return a.line != b.line ? a.line < b.line : a.column_start < b.column_start;
	});
	return diagnostics;
}

std::vector<Diagnostic> check_mexscript(const std::string &p_source) {
	return _check_mexscript(p_source, false);
}

std::string apply_fix(const std::string &p_source, const Fix &p_fix) {
	if (p_fix.action == Fix::REINDENT) {
		return reindent_mexscript(p_source);
	}
	std::vector<std::string> lines = split_lines(p_source);
	std::vector<Edit> edits = p_fix.edits;
	std::sort(edits.begin(), edits.end(), [](const Edit &a, const Edit &b) {
		return a.line != b.line ? a.line > b.line : a.column_start > b.column_start;
	});
	for (const Edit &edit : edits) {
		if (edit.line < 0 || edit.line >= (int)lines.size()) {
			continue;
		}
		if (edit.delete_line) {
			lines.erase(lines.begin() + edit.line);
			continue;
		}
		std::string &line = lines[edit.line];
		const int from = std::clamp(edit.column_start, 0, (int)line.size());
		const int to = std::clamp(edit.column_end, from, (int)line.size());
		line = line.substr(0, from) + edit.text + line.substr(to);
	}
	return join_lines(lines);
}

static std::string _apply_fixes(const std::string &p_source, bool p_safe_only, int *r_count) {
	std::string text = p_source;
	int count = 0;
	for (int pass = 0; pass < 200; pass++) {
		const std::vector<Diagnostic> diagnostics = check_mexscript(text);
		bool applied = false;
		for (const Diagnostic &diagnostic : diagnostics) {
			for (const Fix &fix : diagnostic.fixes) {
				if (p_safe_only && !fix.safe) {
					continue;
				}
				const std::string fixed = apply_fix(text, fix);
				if (fixed != text) {
					text = fixed;
					count++;
					applied = true;
				}
				break;
			}
			if (applied) {
				break;
			}
		}
		if (!applied) {
			break;
		}
	}
	if (r_count) {
		*r_count = count;
	}
	return text;
}

std::string apply_safe_fixes(const std::string &p_source, int *r_count) {
	return _apply_fixes(p_source, true, r_count);
}

std::string apply_all_fixes(const std::string &p_source, int *r_count) {
	return _apply_fixes(p_source, false, r_count);
}

// ---------------------------------------------------------------------------
// Complétion
// ---------------------------------------------------------------------------
namespace {

// 0 : même début ; 1 : même début sans la casse ; 2 : contient ; 3 : lettres dans l'ordre ; -1 : non.
int match_rank(const std::string &p_name, const std::string &p_prefix) {
	if (p_prefix.empty()) {
		return 0;
	}
	if (p_name.compare(0, p_prefix.size(), p_prefix) == 0) {
		return 0;
	}
	const std::string name = str_to_lower(p_name), prefix = str_to_lower(p_prefix);
	if (name.compare(0, prefix.size(), prefix) == 0) {
		return 1;
	}
	if (name.find(prefix) != std::string::npos) {
		return 2;
	}
	size_t j = 0;
	for (size_t i = 0; i < name.size() && j < prefix.size(); i++) {
		if (name[i] == prefix[j]) {
			j++;
		}
	}
	return j == prefix.size() && prefix.size() >= 2 ? 3 : -1;
}

struct Collector {
	std::string prefix;
	std::map<std::string, Completion> found;

	void add(const std::string &p_insert, Completion::Kind p_kind, const std::string &p_detail, int p_priority, const std::string &p_name = "") {
		const std::string &name = p_name.empty() ? p_insert : p_name;
		const int match = match_rank(name, prefix);
		if (match < 0 || name.empty() || (name == prefix && p_kind != Completion::KIND_SNIPPET)) {
			return;
		}
		Completion item;
		item.insert = p_insert;
		item.kind = p_kind;
		item.rank = match * 100 + p_priority;
		item.label = name;
		if (!p_detail.empty()) {
			item.label += "   " + p_detail;
		}
		auto it = found.find(name);
		if (it == found.end() || item.rank < it->second.rank) {
			found[name] = item;
		}
	}

	std::vector<Completion> result() const {
		std::vector<Completion> list;
		for (const auto &entry : found) {
			list.push_back(entry.second);
		}
		std::stable_sort(list.begin(), list.end(), [this](const Completion &a, const Completion &b) {
			if (a.rank != b.rank) {
				return a.rank < b.rank;
			}
			// À rang égal, le nom le plus court d'abord : « play » avant « placeholder_text ».
			if (!prefix.empty() && a.insert.size() != b.insert.size()) {
				return a.insert.size() < b.insert.size();
			}
			return str_to_lower(a.label) < str_to_lower(b.label);
		});
		if (list.size() > 80) {
			list.resize(80);
		}
		return list;
	}
};

void add_members(Collector &r_collector, const String &p_class, int p_priority) {
	std::vector<Member> members;
	class_members(p_class, members);
	for (const Member &member : members) {
		const char *kind = member.kind == Completion::KIND_METHOD ? "méthode" : member.kind == Completion::KIND_PROPERTY ? "propriété" : member.kind == Completion::KIND_SIGNAL ? "signal" : "constante";
		std::string name = member.name;
		std::string detail = std::string(kind) + " de " + member.owner;
		if (member.kind == Completion::KIND_METHOD) {
			name += member.detail == "()" ? "()" : "(…)";
		}
		r_collector.add(member.name, member.kind, detail, p_priority + (member.kind == Completion::KIND_CONSTANT ? 3 : 0), name);
	}
}

} // namespace

std::vector<Completion> complete_mexscript(const std::string &p_source, int p_line, int p_column, const std::string &p_prefix) {
	const std::vector<std::string> lines = split_lines(p_source);
	const std::vector<Token> all = tokenize(join_lines(lines));
	std::vector<Token> tokens;
	for (const Token &token : all) {
		if (token.kind != Token::COMMENT) {
			tokens.push_back(token);
		}
	}
	const Symbols symbols = collect_symbols(tokens);
	Collector collector;
	collector.prefix = p_prefix;

	// Ce qui précède le mot en cours, sur la même ligne.
	std::string before;
	if (p_line >= 0 && p_line < (int)lines.size()) {
		const int start = std::clamp(p_column - (int)p_prefix.size(), 0, (int)lines[p_line].size());
		before = lines[p_line].substr(0, start);
	}
	std::string trimmed = before;
	while (!trimmed.empty() && (trimmed.back() == ' ' || trimmed.back() == '\t')) {
		trimmed.pop_back();
	}
	auto last_word = [](const std::string &p_text) {
		size_t end = p_text.size(), begin = end;
		while (begin > 0 && _ident_char(p_text[begin - 1])) {
			begin--;
		}
		return p_text.substr(begin, end - begin);
	};

	// --- Après un point : membres de l'objet ---
	if (!before.empty() && before.back() == '.') {
		const std::string owner = last_word(before.substr(0, before.size() - 1));
		String type;
		bool statics = false;
		if (owner == "self") {
			type = symbols.extends;
			for (const std::string &name : symbols.functions) {
				collector.add(name, Completion::KIND_FUNCTION, "fonction du script", 0, name + "()");
			}
			for (const std::string &name : symbols.variables) {
				collector.add(name, Completion::KIND_VARIABLE, "variable du script", 1);
			}
		} else if (is_singleton(owner)) {
			type = singleton_class(owner);
		} else if (symbols.types.count(owner) && ClassDB::class_exists(symbols.types.at(owner))) {
			type = symbols.types.at(owner);
		} else if (ClassDB::class_exists(owner)) {
			type = owner;
			statics = true;
		}
		if (type.empty() || statics) {
			// $Chemin.   ou   variable = $Chemin : la classe du nœud, lue dans la scène.
			size_t begin = before.size() - 1;
			while (begin > 0 && (_ident_char(before[begin - 1]) || before[begin - 1] == '/' || before[begin - 1] == '"' || before[begin - 1] == '\'')) {
				begin--;
			}
			String found;
			if (begin > 0 && before[begin - 1] == '$') {
				found = node_type(node_path_of(before.substr(begin - 1, before.size() - begin)));
			} else if (symbols.node_paths.count(owner)) {
				found = node_type(symbols.node_paths.at(owner));
			}
			if (!found.empty()) {
				type = found;
				statics = false;
			}
		}
		if (!type.empty()) {
			if (statics && ClassDB::can_instantiate(type)) {
				collector.add("new", Completion::KIND_METHOD, "crée un objet " + type, 0, "new()");
			}
			add_members(collector, type, 2);
		} else {
			// Objet de type inconnu : tous les membres connus du moteur.
			for (const std::string &name : all_classes()) {
				add_members(collector, name, 5);
			}
		}
		return collector.result();
	}

	// --- Après « extends » : classes ---
	if (last_word(trimmed) == "extends" && trimmed.size() != before.size()) {
		for (const std::string &name : all_classes()) {
			collector.add(name, Completion::KIND_CLASS, "classe", 0);
		}
		return collector.result();
	}

	// --- Après « func » : fonctions appelées par le moteur ---
	if (last_word(trimmed) == "func" && trimmed.size() != before.size()) {
		for (const VirtualMethod &method : VIRTUALS) {
			if (!ClassDB::is_parent_class(symbols.extends, method.base) && symbols.extends != method.base) {
				continue;
			}
			if (std::find(symbols.functions.begin(), symbols.functions.end(), method.name) != symbols.functions.end() && p_prefix != method.name) {
				continue; // déjà écrite
			}
			const std::string signature = std::string(method.name) + "(" + method.arguments + ")";
			collector.add(signature + ":", Completion::KIND_SNIPPET, method.help, 0, signature);
		}
		return collector.result();
	}

	// --- Ailleurs : tout ce qui peut commencer une expression ---
	if (p_prefix.empty()) {
		return {};
	}
	for (const std::string &name : symbols.variables) {
		collector.add(name, Completion::KIND_VARIABLE, "variable du script", 0);
	}
	for (const std::string &name : symbols.functions) {
		collector.add(name, Completion::KIND_FUNCTION, "fonction du script", 1, name + "()");
	}
	for (const std::string &name : get_keywords()) {
		collector.add(name, Completion::KIND_KEYWORD, "mot-clé", 2);
	}
	add_members(collector, symbols.extends, 3);
	for (const std::string &name : all_builtins()) {
		collector.add(name, Completion::KIND_FUNCTION, "fonction intégrée", 4, name + "()");
	}
	if (Engine::get_singleton()) {
		for (const auto &entry : Engine::get_singleton()->get_singletons()) {
			collector.add(entry.first, Completion::KIND_CLASS, "objet global", 4);
		}
	}
	for (const std::string &name : all_classes()) {
		collector.add(name, Completion::KIND_CLASS, "classe", 6);
	}
	static const char *annotations[] = { "export", "export_range", "export_enum", "export_file", "export_multiline", "onready", "tool", "icon" };
	if (!before.empty() && before.back() == '@') {
		collector.found.clear();
		for (const char *name : annotations) {
			collector.add(name, Completion::KIND_KEYWORD, "annotation", 0);
		}
	}
	return collector.result();
}

void set_node_type_resolver(std::function<String(const std::string &p_node_path)> p_resolver) {
	node_type_resolver = std::move(p_resolver);
}

std::vector<Completion> complete_words(const std::string &p_source, const std::vector<std::string> &p_keywords, const std::string &p_prefix) {
	Collector collector;
	collector.prefix = p_prefix;
	if (p_prefix.empty()) {
		return {};
	}
	for (const std::string &keyword : p_keywords) {
		collector.add(keyword, Completion::KIND_KEYWORD, "mot-clé", 1);
	}
	std::map<std::string, int> words;
	size_t i = 0;
	while (i < p_source.size()) {
		if (_ident_start(p_source[i])) {
			const size_t start = i;
			while (i < p_source.size() && _ident_char(p_source[i])) {
				i++;
			}
			words[p_source.substr(start, i - start)]++;
		} else {
			if (_digit(p_source[i])) {
				while (i < p_source.size() && _ident_char(p_source[i])) {
					i++;
				}
			} else {
				i++;
			}
		}
	}
	for (const auto &entry : words) {
		if (entry.first.size() < 2 || (entry.first == p_prefix && entry.second <= 1)) {
			continue;
		}
		collector.add(entry.first, Completion::KIND_VARIABLE, "", 0);
	}
	return collector.result();
}

String describe_symbol(const std::string &p_source, const std::string &p_word) {
	if (p_word.empty() || is_keyword(p_word)) {
		return "";
	}
	if (ClassDB::class_exists(p_word)) {
		const String parent = ClassDB::get_parent_class(p_word);
		return "Classe " + p_word + (parent.empty() ? String() : " (hérite de " + parent + ")") + "\nF1 : ouvrir sa page dans la référence des classes.";
	}
	if (is_singleton(p_word)) {
		return "Objet global " + p_word + " (classe " + singleton_class(p_word) + ")";
	}
	if (mexscript_find_builtin(p_word) != nullptr) {
		return "Fonction intégrée de MexScript : " + p_word + "()";
	}
	for (const VirtualMethod &method : VIRTUALS) {
		if (p_word == method.name) {
			return String("func ") + method.name + "(" + method.arguments + ") : " + method.help + ".";
		}
	}
	const std::vector<Token> tokens = tokenize(join_lines(split_lines(p_source)));
	const Symbols symbols = collect_symbols(tokens);
	std::vector<Member> members;
	class_members(symbols.extends, members);
	for (const Member &member : members) {
		if (member.name != p_word) {
			continue;
		}
		switch (member.kind) {
			case Completion::KIND_METHOD:
				return "Méthode de " + member.owner + " : " + member.name + member.detail;
			case Completion::KIND_PROPERTY:
				return "Propriété de " + member.owner + " : " + member.name + " (" + member.detail + ")";
			case Completion::KIND_SIGNAL:
				return "Signal de " + member.owner + " : " + member.name;
			default:
				return "Constante de " + member.owner + " : " + member.name + " = " + member.detail;
		}
	}
	if (std::find(symbols.functions.begin(), symbols.functions.end(), p_word) != symbols.functions.end()) {
		return "Fonction de ce script : " + p_word + "()";
	}
	return "";
}

} // namespace CodeTools
