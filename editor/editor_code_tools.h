// Outils de l'éditeur de code, sans interface : thèmes de couleurs, mise en forme, vérification
// avec corrections proposées, complétion. Tout est testable sans fenêtre (tests/code).
#pragma once

#include "core/string/ustring.h"

#include <functional>
#include <cstdint>
#include <string>
#include <vector>

namespace CodeTools {

// --- Thèmes ----------------------------------------------------------------------
// Couleurs au format 0xRRGGBB.
struct Theme {
	const char *name;
	bool dark;
	uint32_t background;
	uint32_t text;
	uint32_t keyword;
	uint32_t declaration; // types et mots qui déclarent (var, func, class...)
	uint32_t number;
	uint32_t string;
	uint32_t comment;
	uint32_t punctuation;
	uint32_t identifier; // noms connus : classes du moteur, fonctions intégrées
	uint32_t annotation; // @export, $Chemin, directives
	uint32_t selection;
	uint32_t line_number;
	uint32_t current_line;
	uint32_t cursor;
};
const std::vector<Theme> &get_themes();
// Thème de ce nom, ou nullptr.
const Theme *find_theme(const std::string &p_name);

// --- Analyse lexicale de MexScript -------------------------------------------------
struct Token {
	enum Kind {
		IDENT,
		NUMBER,
		STRING,
		SYMBOL,
		COMMENT,
		ANNOTATION, // @export
		NODEPATH, // $Chemin/Du/Noeud
	};
	Kind kind = IDENT;
	std::string text;
	int line = 0; // à partir de 0
	int column = 0; // en octets, dans la ligne
	int end_line = 0; // différent de « line » pour une chaîne sur plusieurs lignes
	int end_column = 0; // exclusif
	int depth = 0; // nombre de parenthèses, crochets et accolades ouverts avant ce mot
	bool line_start = false; // premier mot d'une ligne logique (hors parenthèses, hors suite « \ »)
	bool space_before = false;
};
std::vector<Token> tokenize(const std::string &p_source);
bool is_keyword(const std::string &p_word);
const std::vector<std::string> &get_keywords();

// --- Mise en forme -----------------------------------------------------------------
struct FormatResult {
	std::string text;
	bool changed = false;
	bool ok = true; // faux : la mise en forme a été abandonnée, « text » est le texte d'origine
	String message;
};
// Met en forme un script MexScript : indentation en tabulations, espaces autour des opérateurs
// et après les virgules, commentaires, lignes vides, fin de fichier. Le résultat a exactement
// les mêmes mots que l'original, dans le même ordre ; sinon rien n'est changé.
FormatResult format_mexscript(const std::string &p_source);
// Pour tous les fichiers texte : espaces en fin de ligne retirés, une seule fin de ligne finale.
std::string tidy_text(const std::string &p_source);
// Convertit seulement l'indentation en tabulations (mêmes blocs).
std::string reindent_mexscript(const std::string &p_source);

// --- Vérification et corrections -----------------------------------------------------
struct Edit {
	int line = 0; // à partir de 0
	int column_start = 0; // en octets
	int column_end = 0; // exclusif
	std::string text;
	bool delete_line = false;
};
struct Fix {
	enum Action {
		EDITS,
		REINDENT, // convertir l'indentation du fichier en tabulations
	};
	String label;
	Action action = EDITS;
	std::vector<Edit> edits;
	bool safe = false; // sans risque : peut être appliquée automatiquement
};
struct Diagnostic {
	enum Severity {
		SEVERITY_ERROR,
		SEVERITY_WARNING,
		SEVERITY_INFO,
	};
	Severity severity = SEVERITY_ERROR;
	int line = 0; // à partir de 0
	int column_start = 0; // en octets
	int column_end = 0; // exclusif ; égal à column_start : toute la ligne
	String message;
	std::vector<Fix> fixes;
};
// Vérifie un script MexScript : erreur du compilateur, puis fautes courantes (deux-points
// oublié, mots d'un autre langage, nom mal orthographié...) avec leurs corrections.
std::vector<Diagnostic> check_mexscript(const std::string &p_source);
std::string apply_fix(const std::string &p_source, const Fix &p_fix);
// Applique toutes les corrections sans risque ; r_count reçoit leur nombre.
std::string apply_safe_fixes(const std::string &p_source, int *r_count = nullptr);
// Applique la première correction de chaque problème, jusqu'à ce qu'il n'y en ait plus.
std::string apply_all_fixes(const std::string &p_source, int *r_count = nullptr);

// --- Complétion ------------------------------------------------------------------------
struct Completion {
	enum Kind {
		KIND_KEYWORD,
		KIND_FUNCTION,
		KIND_METHOD,
		KIND_PROPERTY,
		KIND_SIGNAL,
		KIND_CONSTANT,
		KIND_CLASS,
		KIND_VARIABLE,
		KIND_SNIPPET,
	};
	std::string insert;
	std::string label; // texte montré dans la liste
	Kind kind = KIND_KEYWORD;
	int rank = 0; // plus petit : plus haut dans la liste
};
// Propositions pour le mot « p_prefix » qui se termine à la colonne p_column (en octets) de la
// ligne p_line (à partir de 0).
std::vector<Completion> complete_mexscript(const std::string &p_source, int p_line, int p_column, const std::string &p_prefix);
// Propositions pour les autres langages : mots-clés fournis et noms déjà écrits dans le fichier.
// Donne la classe du nœud désigné par un chemin (« Sprite », « Corps/Forme ») depuis le nœud
// qui porte le script : l'éditeur la lit dans la scène ouverte. Sert à compléter après
// « $Sprite. » ou après une variable « var sprite = $Sprite ». Chaîne vide : inconnue.
void set_node_type_resolver(std::function<String(const std::string &p_node_path)> p_resolver);
std::vector<Completion> complete_words(const std::string &p_source, const std::vector<std::string> &p_keywords, const std::string &p_prefix);
// Aide courte sur un mot (classe, fonction intégrée, méthode de la classe de base) ; vide si inconnu.
String describe_symbol(const std::string &p_source, const std::string &p_word);

// --- Divers ------------------------------------------------------------------------------
// Distance d'édition entre deux mots (insertion, suppression, remplacement, inversion).
int edit_distance(const std::string &p_a, const std::string &p_b);
// Le plus proche de p_word dans p_candidates, ou "" si aucun n'est assez proche.
std::string closest_word(const std::string &p_word, const std::vector<std::string> &p_candidates);
// Position en caractères (et non en octets) dans une ligne UTF-8, et l'inverse.
int utf8_index(const std::string &p_line, int p_byte_column);
int utf8_byte(const std::string &p_line, int p_index);
std::vector<std::string> split_lines(const std::string &p_source);

} // namespace CodeTools
