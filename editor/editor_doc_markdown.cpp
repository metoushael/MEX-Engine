// Documentation intégrée : lecture du Markdown et organisation en pages (voir l'en-tête).
// Seule la partie de Markdown employée par README.md et docs/*.md est lue : titres,
// paragraphes, gras, italique, code, liens, images, listes, tableaux, citations, blocs de code.
#include "editor_doc_markdown.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>

namespace DocMarkdown {

namespace {

bool is_space(char p_c) {
	return p_c == ' ' || p_c == '\t';
}

std::string strip(const std::string &p_text) {
	size_t start = 0;
	size_t end = p_text.size();
	while (start < end && (is_space(p_text[start]) || p_text[start] == '\r')) {
		start++;
	}
	while (end > start && (is_space(p_text[end - 1]) || p_text[end - 1] == '\r')) {
		end--;
	}
	return p_text.substr(start, end - start);
}

int leading_spaces(const std::string &p_line) {
	int count = 0;
	for (char c : p_line) {
		if (c == ' ') {
			count++;
		} else if (c == '\t') {
			count += 4;
		} else {
			break;
		}
	}
	return count;
}

bool starts_with(const std::string &p_text, const char *p_prefix) {
	return p_text.compare(0, strlen(p_prefix), p_prefix) == 0;
}

// Point de code UTF-8 à p_index ; avance p_index. Un octet invalide est rendu tel quel.
unsigned int next_code_point(const std::string &p_text, size_t &p_index) {
	const unsigned char c = (unsigned char)p_text[p_index];
	int extra = 0;
	unsigned int code = c;
	if (c >= 0xf0) {
		extra = 3;
		code = c & 0x07;
	} else if (c >= 0xe0) {
		extra = 2;
		code = c & 0x0f;
	} else if (c >= 0xc0) {
		extra = 1;
		code = c & 0x1f;
	}
	p_index++;
	for (int i = 0; i < extra && p_index < p_text.size() && ((unsigned char)p_text[p_index] & 0xc0) == 0x80; i++) {
		code = (code << 6) | ((unsigned char)p_text[p_index] & 0x3f);
		p_index++;
	}
	return code;
}

void append_code_point(std::string &r_text, unsigned int p_code) {
	if (p_code < 0x80) {
		r_text += (char)p_code;
	} else if (p_code < 0x800) {
		r_text += (char)(0xc0 | (p_code >> 6));
		r_text += (char)(0x80 | (p_code & 0x3f));
	} else if (p_code < 0x10000) {
		r_text += (char)(0xe0 | (p_code >> 12));
		r_text += (char)(0x80 | ((p_code >> 6) & 0x3f));
		r_text += (char)(0x80 | (p_code & 0x3f));
	} else {
		r_text += (char)(0xf0 | (p_code >> 18));
		r_text += (char)(0x80 | ((p_code >> 12) & 0x3f));
		r_text += (char)(0x80 | ((p_code >> 6) & 0x3f));
		r_text += (char)(0x80 | (p_code & 0x3f));
	}
}

// Minuscule d'une lettre latine (ASCII, Latin-1, Œ).
unsigned int lower_code_point(unsigned int p_code) {
	if (p_code >= 'A' && p_code <= 'Z') {
		return p_code + 32;
	}
	if (p_code >= 0xc0 && p_code <= 0xde && p_code != 0xd7) {
		return p_code + 32;
	}
	if (p_code == 0x152) {
		return 0x153;
	}
	return p_code;
}

void add_span(Spans &r_spans, const std::string &p_text, int p_style, const std::string &p_link) {
	if (p_text.empty()) {
		return;
	}
	if (!r_spans.empty() && r_spans.back().style == p_style && r_spans.back().link == p_link) {
		r_spans.back().text += p_text;
		return;
	}
	Span span;
	span.text = p_text;
	span.style = p_style;
	span.link = p_link;
	r_spans.push_back(span);
}

// Fin d'un passage de code ouvert à p_from par p_ticks accents graves ; npos s'il ne se ferme pas.
size_t find_code_end(const std::string &p_text, size_t p_from, size_t p_ticks) {
	size_t i = p_from;
	while (i < p_text.size()) {
		if (p_text[i] != '`') {
			i++;
			continue;
		}
		size_t run = 0;
		while (i + run < p_text.size() && p_text[i + run] == '`') {
			run++;
		}
		if (run == p_ticks) {
			return i;
		}
		i += run;
	}
	return std::string::npos;
}

// Position de la marque fermante (« ** » ou « * ») à partir de p_from, hors passages de code.
size_t find_closer(const std::string &p_text, size_t p_from, const char *p_marker) {
	const size_t length = strlen(p_marker);
	size_t i = p_from;
	while (i < p_text.size()) {
		const char c = p_text[i];
		if (c == '\\') {
			i += 2;
			continue;
		}
		if (c == '`') {
			size_t run = 0;
			while (i + run < p_text.size() && p_text[i + run] == '`') {
				run++;
			}
			const size_t end = find_code_end(p_text, i + run, run);
			i = end == std::string::npos ? i + run : end + run;
			continue;
		}
		if (c == '*') {
			size_t run = 0;
			while (i + run < p_text.size() && p_text[i + run] == '*') {
				run++;
			}
			if (run == length && i > p_from && !is_space(p_text[i - 1])) {
				return i;
			}
			if (length == 2 && run == 3 && i > p_from) {
				return i + 1; // « *texte** » fermé par « *** » : les deux dernières étoiles
			}
			i += run;
			continue;
		}
		i++;
	}
	return std::string::npos;
}

void parse_inline_into(Spans &r_spans, const std::string &p_text, int p_style, const std::string &p_link) {
	std::string pending;
	const auto flush = [&]() {
		add_span(r_spans, pending, p_style, p_link);
		pending.clear();
	};
	size_t i = 0;
	while (i < p_text.size()) {
		const char c = p_text[i];
		if (c == '\\' && i + 1 < p_text.size() && strchr("\\`*_{}[]()#+-.!|<>~", p_text[i + 1])) {
			pending += p_text[i + 1];
			i += 2;
			continue;
		}
		if (c == '`') {
			size_t run = 0;
			while (i + run < p_text.size() && p_text[i + run] == '`') {
				run++;
			}
			const size_t end = find_code_end(p_text, i + run, run);
			if (end != std::string::npos) {
				std::string code = p_text.substr(i + run, end - i - run);
				if (code.size() >= 2 && code.front() == ' ' && code.back() == ' ' && strip(code) != "") {
					code = code.substr(1, code.size() - 2);
				}
				flush();
				add_span(r_spans, code, p_style | Span::CODE, p_link);
				i = end + run;
				continue;
			}
			pending.append(run, '`');
			i += run;
			continue;
		}
		if (c == '[' || (c == '!' && i + 1 < p_text.size() && p_text[i + 1] == '[')) {
			const size_t open = c == '!' ? i + 1 : i;
			// Crochet fermant correspondant, suivi de « (cible) ».
			int depth = 0;
			size_t close = std::string::npos;
			for (size_t j = open; j < p_text.size(); j++) {
				if (p_text[j] == '\\') {
					j++;
				} else if (p_text[j] == '[') {
					depth++;
				} else if (p_text[j] == ']') {
					depth--;
					if (depth == 0) {
						close = j;
						break;
					}
				}
			}
			if (close != std::string::npos && close + 1 < p_text.size() && p_text[close + 1] == '(') {
				const size_t end = p_text.find(')', close + 2);
				if (end != std::string::npos) {
					std::string target = strip(p_text.substr(close + 2, end - close - 2));
					const size_t title = target.find(" \"");
					if (title != std::string::npos) {
						target = strip(target.substr(0, title));
					}
					flush();
					parse_inline_into(r_spans, p_text.substr(open + 1, close - open - 1), p_style, target);
					i = end + 1;
					continue;
				}
			}
			pending += c;
			i++;
			continue;
		}
		if (c == '*') {
			const bool strong = i + 1 < p_text.size() && p_text[i + 1] == '*';
			const size_t length = strong ? 2 : 1;
			if (i + length < p_text.size() && !is_space(p_text[i + length])) {
				const size_t end = find_closer(p_text, i + length, strong ? "**" : "*");
				if (end != std::string::npos) {
					flush();
					parse_inline_into(r_spans, p_text.substr(i + length, end - i - length), p_style | (strong ? Span::BOLD : Span::ITALIC), p_link);
					i = end + length;
					continue;
				}
			}
			pending.append(length, '*');
			i += length;
			continue;
		}
		if (c == '<' && (p_text.compare(i + 1, 7, "http://") == 0 || p_text.compare(i + 1, 8, "https://") == 0)) {
			const size_t end = p_text.find('>', i);
			if (end != std::string::npos) {
				const std::string url = p_text.substr(i + 1, end - i - 1);
				flush();
				add_span(r_spans, url, p_style, url);
				i = end + 1;
				continue;
			}
		}
		if (c == '&') {
			static const struct {
				const char *name;
				const char *text;
			} entities[] = { { "&nbsp;", "\xc2\xa0" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&amp;", "&" }, { "&quot;", "\"" } };
			bool found = false;
			for (const auto &entity : entities) {
				if (p_text.compare(i, strlen(entity.name), entity.name) == 0) {
					pending += entity.text;
					i += strlen(entity.name);
					found = true;
					break;
				}
			}
			if (found) {
				continue;
			}
		}
		pending += c;
		i++;
	}
	flush();
}

bool is_fence(const std::string &p_stripped) {
	return starts_with(p_stripped, "```") || starts_with(p_stripped, "~~~");
}

bool is_rule(const std::string &p_stripped) {
	if (p_stripped.size() < 3) {
		return false;
	}
	const char first = p_stripped[0];
	if (first != '-' && first != '*' && first != '_') {
		return false;
	}
	int count = 0;
	for (char c : p_stripped) {
		if (c == first) {
			count++;
		} else if (!is_space(c)) {
			return false;
		}
	}
	return count >= 3;
}

int heading_level(const std::string &p_stripped) {
	size_t level = 0;
	while (level < p_stripped.size() && p_stripped[level] == '#') {
		level++;
	}
	if (level < 1 || level > 6 || level >= p_stripped.size() || !is_space(p_stripped[level])) {
		return 0;
	}
	return (int)level;
}

// Début d'élément de liste : rend la longueur de la marque (« - », « 12. »), 0 sinon.
size_t list_marker(const std::string &p_stripped, bool &r_ordered, int &r_number) {
	if (p_stripped.size() >= 2 && (p_stripped[0] == '-' || p_stripped[0] == '*' || p_stripped[0] == '+') && is_space(p_stripped[1])) {
		r_ordered = false;
		r_number = 0;
		return 2;
	}
	size_t digits = 0;
	while (digits < p_stripped.size() && p_stripped[digits] >= '0' && p_stripped[digits] <= '9') {
		digits++;
	}
	if (digits > 0 && digits < 10 && digits + 1 < p_stripped.size() && (p_stripped[digits] == '.' || p_stripped[digits] == ')') && is_space(p_stripped[digits + 1])) {
		r_ordered = true;
		r_number = atoi(p_stripped.substr(0, digits).c_str());
		return digits + 2;
	}
	return 0;
}

bool is_table_separator(const std::string &p_stripped) {
	if (p_stripped.empty() || p_stripped.find('-') == std::string::npos) {
		return false;
	}
	for (char c : p_stripped) {
		if (c != '|' && c != '-' && c != ':' && !is_space(c)) {
			return false;
		}
	}
	return true;
}

std::vector<std::string> split_row(const std::string &p_stripped) {
	std::vector<std::string> cells;
	std::string cell;
	bool in_code = false;
	size_t i = 0;
	if (!p_stripped.empty() && p_stripped[0] == '|') {
		i = 1;
	}
	for (; i < p_stripped.size(); i++) {
		const char c = p_stripped[i];
		if (c == '\\' && i + 1 < p_stripped.size() && p_stripped[i + 1] == '|') {
			cell += '|';
			i++;
		} else if (c == '`') {
			in_code = !in_code;
			cell += c;
		} else if (c == '|' && !in_code) {
			cells.push_back(strip(cell));
			cell.clear();
		} else {
			cell += c;
		}
	}
	if (!strip(cell).empty()) {
		cells.push_back(strip(cell));
	}
	return cells;
}

// Ligne faite d'une seule image : « ![légende](chemin) ».
bool parse_image_line(const std::string &p_stripped, Block &r_block) {
	if (!starts_with(p_stripped, "![") || p_stripped.back() != ')') {
		return false;
	}
	const size_t close = p_stripped.find("](");
	if (close == std::string::npos || p_stripped.find("](", close + 1) != std::string::npos) {
		return false;
	}
	r_block.kind = Block::IMAGE;
	r_block.info = p_stripped.substr(2, close - 2);
	r_block.text = strip(p_stripped.substr(close + 2, p_stripped.size() - close - 3));
	return true;
}

} // namespace

Spans parse_inline(const std::string &p_text) {
	Spans spans;
	parse_inline_into(spans, p_text, 0, std::string());
	return spans;
}

std::string plain_text(const Spans &p_spans) {
	std::string text;
	for (const Span &span : p_spans) {
		text += span.text;
	}
	return text;
}

std::string make_anchor(const std::string &p_title) {
	std::string anchor;
	size_t i = 0;
	while (i < p_title.size()) {
		const unsigned int code = lower_code_point(next_code_point(p_title, i));
		if (code == ' ') {
			anchor += '-';
		} else if (code < 0x80) {
			if ((code >= 'a' && code <= 'z') || (code >= '0' && code <= '9') || code == '-' || code == '_') {
				anchor += (char)code;
			}
		} else if ((code >= 0xa0 && code <= 0xbf) || code == 0xd7 || code == 0xf7 || (code >= 0x2000 && code <= 0x2bff) || (code >= 0x3000 && code <= 0x303f)) {
			// Ponctuation et symboles : guillemets, tirets longs, flèches... sont retirés.
		} else {
			append_code_point(anchor, code);
		}
	}
	return anchor;
}

std::string fold(const std::string &p_text) {
	std::string folded;
	folded.reserve(p_text.size());
	size_t i = 0;
	while (i < p_text.size()) {
		if ((unsigned char)p_text[i] < 0x80) {
			const char c = p_text[i++];
			folded += (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
			continue;
		}
		const unsigned int code = lower_code_point(next_code_point(p_text, i));
		const char *base = nullptr;
		if (code >= 0xe0 && code <= 0xe5) {
			base = "a";
		} else if (code == 0xe6) {
			base = "ae";
		} else if (code == 0xe7) {
			base = "c";
		} else if (code >= 0xe8 && code <= 0xeb) {
			base = "e";
		} else if (code >= 0xec && code <= 0xef) {
			base = "i";
		} else if (code == 0xf1) {
			base = "n";
		} else if ((code >= 0xf2 && code <= 0xf6) || code == 0xf8) {
			base = "o";
		} else if (code >= 0xf9 && code <= 0xfc) {
			base = "u";
		} else if (code == 0xfd || code == 0xff) {
			base = "y";
		} else if (code == 0x153) {
			base = "oe";
		} else if (code == 0x2019) {
			base = "'";
		} else if (code == 0xa0 || code == 0x202f) {
			base = " ";
		}
		if (base) {
			folded += base;
		} else {
			append_code_point(folded, code);
		}
	}
	return folded;
}

std::vector<Block> parse(const std::string &p_source) {
	// Lignes, sans retour chariot.
	std::vector<std::string> lines;
	{
		size_t start = 0;
		while (start <= p_source.size()) {
			size_t end = p_source.find('\n', start);
			if (end == std::string::npos) {
				end = p_source.size();
			}
			std::string line = p_source.substr(start, end - start);
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			lines.push_back(line);
			start = end + 1;
		}
	}
	std::vector<Block> blocks;
	std::vector<int> list_indents; // retraits des listes ouvertes, de la plus externe à la plus interne
	int content_indent = -1; // retrait du texte du dernier élément de liste ; -1 hors liste

	const auto block_start = [&](const std::string &p_stripped) {
		bool ordered = false;
		int number = 0;
		Block image;
		return p_stripped.empty() || is_fence(p_stripped) || heading_level(p_stripped) > 0 || p_stripped[0] == '>' || p_stripped[0] == '|' || is_rule(p_stripped) || list_marker(p_stripped, ordered, number) > 0 || parse_image_line(p_stripped, image);
	};

	size_t i = 0;
	while (i < lines.size()) {
		const std::string &line = lines[i];
		const std::string stripped = strip(line);
		const int indent = leading_spaces(line);
		if (stripped.empty()) {
			i++;
			continue;
		}
		// Hors d'une liste dès qu'une ligne revient à la marge.
		const bool in_list = content_indent >= 0 && indent >= content_indent;
		bool ordered = false;
		int number = 0;
		const size_t marker = is_rule(stripped) ? 0 : list_marker(stripped, ordered, number);
		if (!in_list && marker == 0) {
			list_indents.clear();
			content_indent = -1;
		}
		const int nested = (in_list && marker == 0) ? (int)list_indents.size() : 0;

		if (is_fence(stripped)) {
			Block block;
			block.kind = Block::CODE;
			block.indent = nested;
			block.info = strip(stripped.substr(3));
			const std::string closing = stripped.substr(0, 3);
			i++;
			while (i < lines.size() && !starts_with(strip(lines[i]), closing.c_str())) {
				// Le retrait de la clôture (bloc placé dans une liste) est retiré de chaque ligne.
				std::string code = lines[i];
				int removed = 0;
				while (removed < indent && !code.empty() && code[0] == ' ') {
					code.erase(0, 1);
					removed++;
				}
				block.text += code;
				block.text += '\n';
				i++;
			}
			i++; // la clôture
			blocks.push_back(block);
			continue;
		}
		if (stripped[0] == '<' && stripped.size() > 1 && (isalpha((unsigned char)stripped[1]) || stripped[1] == '/' || stripped[1] == '!')) {
			// Bloc HTML (le logo centré en tête du README) : ignoré jusqu'à la ligne vide.
			while (i < lines.size() && !strip(lines[i]).empty()) {
				i++;
			}
			continue;
		}
		if (const int level = heading_level(stripped)) {
			Block block;
			block.kind = Block::HEADING;
			block.level = level;
			std::string title = strip(stripped.substr((size_t)level));
			// Dièses de fermeture (« ## Titre ## ») : seulement s'ils sont séparés du texte par
			// une espace, pour ne pas abîmer un titre qui finit par « C# ».
			size_t closing = title.size();
			while (closing > 0 && title[closing - 1] == '#') {
				closing--;
			}
			if (closing < title.size() && closing > 0 && title[closing - 1] == ' ') {
				title.resize(closing);
			}
			block.spans = parse_inline(strip(title));
			blocks.push_back(block);
			i++;
			continue;
		}
		if (is_rule(stripped)) {
			Block block;
			block.kind = Block::RULE;
			blocks.push_back(block);
			i++;
			continue;
		}
		if (stripped[0] == '>') {
			// Citation : un bloc par paragraphe.
			std::string text;
			const auto flush = [&]() {
				if (!text.empty()) {
					Block block;
					block.kind = Block::QUOTE;
					block.indent = nested;
					block.spans = parse_inline(text);
					blocks.push_back(block);
					text.clear();
				}
			};
			while (i < lines.size()) {
				const std::string current = strip(lines[i]);
				if (current.empty() || current[0] != '>') {
					break;
				}
				const std::string content = strip(current.substr(1));
				if (content.empty()) {
					flush();
				} else {
					text += (text.empty() ? "" : " ") + content;
				}
				i++;
			}
			flush();
			continue;
		}
		if (stripped[0] == '|' && i + 1 < lines.size() && is_table_separator(strip(lines[i + 1]))) {
			Block block;
			block.kind = Block::TABLE;
			block.indent = nested;
			size_t columns = 0;
			while (i < lines.size()) {
				const std::string current = strip(lines[i]);
				if (current.empty() || current[0] != '|') {
					break;
				}
				if (!(block.rows.size() == 1 && is_table_separator(current))) {
					std::vector<Spans> row;
					for (const std::string &cell : split_row(current)) {
						row.push_back(parse_inline(cell));
					}
					columns = std::max(columns, row.size());
					block.rows.push_back(row);
				} else {
					block.rows.push_back(std::vector<Spans>()); // la ligne de tirets, retirée plus bas
				}
				i++;
			}
			if (block.rows.size() > 1) {
				block.rows.erase(block.rows.begin() + 1);
			}
			for (std::vector<Spans> &row : block.rows) {
				row.resize(columns);
			}
			blocks.push_back(block);
			continue;
		}
		{
			Block image;
			if (parse_image_line(stripped, image)) {
				image.indent = nested;
				blocks.push_back(image);
				i++;
				continue;
			}
		}
		if (marker > 0) {
			while (!list_indents.empty() && list_indents.back() > indent) {
				list_indents.pop_back();
			}
			if (list_indents.empty() || list_indents.back() < indent) {
				list_indents.push_back(indent);
			}
			content_indent = indent + (int)marker;
			Block block;
			block.kind = Block::LIST_ITEM;
			block.indent = (int)list_indents.size() - 1;
			block.ordered = ordered;
			block.number = number;
			std::string text = strip(stripped.substr(marker));
			i++;
			while (i < lines.size() && !block_start(strip(lines[i]))) {
				text += " " + strip(lines[i]);
				i++;
			}
			block.spans = parse_inline(text);
			blocks.push_back(block);
			continue;
		}
		// Paragraphe : lignes jointes jusqu'à la ligne vide ou au bloc suivant.
		Block block;
		block.kind = Block::PARAGRAPH;
		block.indent = nested;
		std::string text = stripped;
		i++;
		while (i < lines.size() && !block_start(strip(lines[i]))) {
			text += " " + strip(lines[i]);
			i++;
		}
		block.spans = parse_inline(text);
		blocks.push_back(block);
	}
	return blocks;
}

void Book::add_file(const std::string &p_file, const std::string &p_group, const std::string &p_source) {
	std::vector<Block> blocks = parse(p_source);
	// Ancres : comme sur GitHub, un titre répété reçoit un suffixe -1, -2...
	std::map<std::string, int> used;
	for (Block &block : blocks) {
		if (block.kind == Block::HEADING) {
			const std::string base = make_anchor(plain_text(block.spans));
			const int count = used[base]++;
			block.info = count == 0 ? base : base + "-" + std::to_string(count);
		}
	}
	Page page;
	page.file = p_file;
	page.group = p_group;
	const auto finish = [&]() {
		if (page.title.empty()) {
			page.title = p_group;
		}
		bool content = false;
		for (const Block &block : page.blocks) {
			if (block.kind != Block::HEADING) {
				content = true;
			}
		}
		if (content) {
			std::string text = page.title + "\n";
			for (const Block &block : page.blocks) {
				text += plain_text(block.spans) + "\n";
				if (block.kind == Block::CODE) {
					text += block.text + "\n";
				}
				for (const std::vector<Spans> &row : block.rows) {
					for (const Spans &cell : row) {
						text += plain_text(cell) + " ";
					}
					text += "\n";
				}
			}
			page.search_text = fold(text);
			pages.push_back(page);
		}
		page.blocks.clear();
		page.sections.clear();
		page.title.clear();
		page.anchor.clear();
	};
	for (const Block &block : blocks) {
		if (block.kind == Block::HEADING && block.level == 2) {
			finish();
			page.title = plain_text(block.spans);
			page.anchor = block.info;
		} else if (block.kind == Block::HEADING && block.level == 1 && page.title.empty()) {
			page.title = plain_text(block.spans);
		} else if (block.kind == Block::HEADING && block.level >= 3) {
			Section section;
			section.title = plain_text(block.spans);
			section.anchor = block.info;
			section.level = block.level;
			section.block = (int)page.blocks.size();
			page.sections.push_back(section);
		}
		page.blocks.push_back(block);
	}
	finish();
}

int Book::find(const std::string &p_file, const std::string &p_anchor) const {
	for (size_t i = 0; i < pages.size(); i++) {
		const Page &page = pages[i];
		if (page.file != p_file) {
			continue;
		}
		if (p_anchor.empty() || page.anchor == p_anchor) {
			return (int)i;
		}
		for (const Block &block : page.blocks) {
			if (block.kind == Block::HEADING && block.info == p_anchor) {
				return (int)i;
			}
		}
	}
	return -1;
}

std::string resolve_path(const std::string &p_from_file, const std::string &p_relative) {
	std::vector<std::string> parts;
	const auto push = [&](const std::string &p_path) {
		size_t start = 0;
		while (start <= p_path.size()) {
			size_t end = p_path.find('/', start);
			if (end == std::string::npos) {
				end = p_path.size();
			}
			const std::string part = p_path.substr(start, end - start);
			if (part == "..") {
				if (!parts.empty()) {
					parts.pop_back();
				}
			} else if (!part.empty() && part != ".") {
				parts.push_back(part);
			}
			start = end + 1;
		}
	};
	const size_t slash = p_from_file.rfind('/');
	if (slash != std::string::npos && !starts_with(p_relative, "/")) {
		push(p_from_file.substr(0, slash));
	}
	push(p_relative);
	std::string path;
	for (const std::string &part : parts) {
		path += (path.empty() ? "" : "/") + part;
	}
	return path;
}

Link Book::resolve(const std::string &p_from_file, const std::string &p_href) const {
	Link link;
	if (p_href.empty()) {
		return link;
	}
	if (p_href.find("://") != std::string::npos || starts_with(p_href, "mailto:")) {
		link.kind = Link::URL;
		link.target = p_href;
		return link;
	}
	const size_t hash = p_href.find('#');
	const std::string path = hash == std::string::npos ? p_href : p_href.substr(0, hash);
	// Sur GitHub, l'ancre d'un lien s'écrit en minuscules ; les nôtres le sont déjà.
	const std::string anchor = hash == std::string::npos ? std::string() : p_href.substr(hash + 1);
	const std::string file = path.empty() ? p_from_file : resolve_path(p_from_file, path);
	const size_t dot = file.rfind('.');
	const std::string extension = dot == std::string::npos ? std::string() : file.substr(dot + 1);
	if (extension == "png" || extension == "jpg" || extension == "jpeg") {
		if (find_file(file)) {
			link.kind = Link::IMAGE;
			link.target = file;
		}
		return link;
	}
	const int page = find(file, anchor);
	if (page >= 0) {
		link.kind = Link::PAGE;
		link.page = page;
		link.anchor = anchor == pages[(size_t)page].anchor ? std::string() : anchor;
	}
	return link;
}

const MexDocFile *find_file(const std::string &p_path) {
	for (int i = 0; i < MEX_DOC_FILE_COUNT; i++) {
		if (p_path == MEX_DOC_FILES[i].path) {
			return &MEX_DOC_FILES[i];
		}
	}
	return nullptr;
}

std::string file_text(const std::string &p_path) {
	const MexDocFile *file = find_file(p_path);
	return file ? std::string((const char *)file->data, file->size) : std::string();
}

} // namespace DocMarkdown
