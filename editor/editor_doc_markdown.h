// Documentation intégrée : lecture du Markdown et organisation en pages. Sans interface,
// donc testable (tests/code/essais_code.cpp). L'affichage est dans editor_doc.cpp.
//
// Les pages viennent de README.md (le manuel), docs/tutoriel.md et docs/mexscript.md,
// incorporés à l'éditeur avec leurs captures d'écran par cmake/embarquer_doc.cmake : ce sont
// les mêmes fichiers que ceux affichés sur GitHub, il n'y a donc qu'un texte à tenir à jour.
#pragma once

#include <string>
#include <vector>

// Un fichier incorporé : chemin depuis la racine des sources (« docs/editeur.png »).
struct MexDocFile {
	const char *path;
	const unsigned char *data;
	unsigned int size;
};
extern const MexDocFile MEX_DOC_FILES[]; // terminé par une entrée nulle
extern const int MEX_DOC_FILE_COUNT;

namespace DocMarkdown {

// Morceau de texte d'un seul style.
struct Span {
	enum Style {
		BOLD = 1,
		ITALIC = 2,
		CODE = 4,
	};
	std::string text;
	int style = 0;
	std::string link; // cible du lien, vide s'il n'y en a pas
};
typedef std::vector<Span> Spans;

struct Block {
	enum Kind {
		HEADING,
		PARAGRAPH,
		CODE,
		LIST_ITEM,
		TABLE,
		IMAGE,
		QUOTE,
		RULE,
	};
	Kind kind = PARAGRAPH;
	int level = 0; // titre : 1 à 6
	int indent = 0; // élément de liste : profondeur ; paragraphe ou code dans une liste : retrait
	bool ordered = false; // élément de liste numérotée
	int number = 0;
	Spans spans; // titre, paragraphe, élément de liste, citation
	std::string text; // code : le texte ; image : son chemin
	std::string info; // code : le langage ; image : sa légende ; titre : son ancre (posée par Book::add_file)
	std::vector<std::vector<Spans>> rows; // tableau ; la première ligne est l'en-tête
};

std::vector<Block> parse(const std::string &p_source);
Spans parse_inline(const std::string &p_text);
std::string plain_text(const Spans &p_spans);
// Ancre d'un titre, comme sur GitHub : « Éditeur de code » -> « éditeur-de-code ».
std::string make_anchor(const std::string &p_title);
// Minuscules sans accents, pour la recherche : « Éditeur » -> « editeur ».
std::string fold(const std::string &p_text);

struct Section {
	std::string title;
	std::string anchor;
	int level = 3;
	int block = 0; // rang du titre dans Page::blocks
};

struct Page {
	std::string file; // « README.md »
	std::string group; // « Manuel »
	std::string title;
	std::string anchor; // ancre de son titre ; vide pour l'introduction d'un fichier
	std::vector<Block> blocks;
	std::vector<Section> sections; // sous-titres
	std::string search_text; // texte replié, pour la recherche
};

struct Link {
	enum Kind {
		NONE, // cible introuvable
		PAGE,
		URL,
		IMAGE,
	};
	Kind kind = NONE;
	int page = -1;
	std::string anchor; // sous-titre visé dans la page, ou vide
	std::string target; // adresse, ou chemin de l'image incorporée
};

struct Book {
	std::vector<Page> pages;

	// Découpe un fichier en pages : une par titre de niveau 2, précédées de l'introduction.
	void add_file(const std::string &p_file, const std::string &p_group, const std::string &p_source);
	// Page de ce fichier qui porte cette ancre (titre de page ou sous-titre) ; -1 sinon.
	int find(const std::string &p_file, const std::string &p_anchor) const;
	Link resolve(const std::string &p_from_file, const std::string &p_href) const;
};

// « docs/tutoriel.md » + « ../README.md » -> « README.md ».
std::string resolve_path(const std::string &p_from_file, const std::string &p_relative);
const MexDocFile *find_file(const std::string &p_path);
std::string file_text(const std::string &p_path);

} // namespace DocMarkdown
