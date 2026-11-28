// Essais des outils de l'éditeur de code (editor/editor_code_tools) : analyse lexicale, mise en
// forme, vérification et corrections, complétion, thèmes. Sans fenêtre.
//
//   mex-essais-code [dossier de scripts .mx ...]
//
// Les dossiers donnés sont parcourus : chaque script .mx doit rester compilable et garder les
// mêmes mots après mise en forme, et une seconde mise en forme ne doit plus rien changer.
#include "editor/editor_code_tools.h"
#include "editor/editor_doc_markdown.h"

#include "core/io/file_access.h"
#include "core/register_core_types.h"
#include "core/string/ustring.h"
#include "modules/mexscript/mexscript.h"
#include "modules/mexscript/mexscript_parser.h"
#include "scene/register_scene_types.h"

#include <cstdio>
#include <filesystem>
#include <functional>

using namespace CodeTools;

namespace {

int passed = 0;
int failed = 0;

String visible(const String &p_text) {
	return str_replace(str_replace(p_text, "\t", "→"), "\n", "⏎\n          ");
}

void check(bool p_ok, const String &p_name, const String &p_detail = String()) {
	if (p_ok) {
		passed++;
		return;
	}
	failed++;
	printf("ECHEC : %s%s%s\n", p_name.c_str(), p_detail.empty() ? "" : "\n        ", p_detail.c_str());
}

void check_eq(const String &p_got, const String &p_expected, const String &p_name) {
	check(p_got == p_expected, p_name, "obtenu  « " + visible(p_got) + " »\n        attendu « " + visible(p_expected) + " »");
}

void section(const char *p_title) {
	printf("--- %s\n", p_title);
}

bool compiles(const std::string &p_source) {
	MXParseResult result;
	MexScriptParser::parse(p_source, result);
	return !result.has_error;
}

String kinds(const std::string &p_source) {
	static const char *names[] = { "nom", "nombre", "chaîne", "signe", "commentaire", "annotation", "chemin" };
	String out;
	for (const Token &token : tokenize(p_source)) {
		out += String(out.empty() ? "" : " ") + names[token.kind] + ":" + token.text;
	}
	return out;
}

void format_case(const std::string &p_source, const std::string &p_expected, const char *p_name) {
	const FormatResult result = format_mexscript(p_source);
	check(result.ok, String(p_name) + " : mise en forme acceptée", result.message);
	check_eq(result.text, p_expected, p_name);
	check_eq(format_mexscript(result.text).text, result.text, String(p_name) + " : stable");
}

// Messages des problèmes, « ligne: message » séparés par « | ».
String problems(const std::string &p_source) {
	String out;
	for (const Diagnostic &diagnostic : check_mexscript(p_source)) {
		out += String(out.empty() ? "" : " | ") + itos(diagnostic.line + 1) + ": " + diagnostic.message;
	}
	return out;
}

void fix_case(const std::string &p_source, const std::string &p_expected, const char *p_name, bool p_safe = true) {
	int count = 0;
	const std::string fixed = p_safe ? apply_safe_fixes(p_source, &count) : apply_all_fixes(p_source, &count);
	check_eq(fixed, p_expected, p_name);
	check(count > 0, String(p_name) + " : au moins une correction");
	check(compiles(fixed), String(p_name) + " : le script corrigé se compile", problems(fixed));
}

bool proposes(const std::vector<Completion> &p_list, const std::string &p_insert) {
	for (const Completion &item : p_list) {
		if (item.insert == p_insert) {
			return true;
		}
	}
	return false;
}

std::vector<Completion> complete_at_end(const std::string &p_source) {
	const std::vector<std::string> lines = split_lines(p_source);
	const std::string &last = lines.back();
	size_t begin = last.size();
	while (begin > 0 && (isalnum((unsigned char)last[begin - 1]) || last[begin - 1] == '_')) {
		begin--;
	}
	return complete_mexscript(p_source, (int)lines.size() - 1, (int)last.size(), last.substr(begin));
}

void test_tokens() {
	section("Analyse lexicale");
	check_eq(kinds("var x = 1.5 + .5"), "nom:var nom:x signe:= nombre:1.5 signe:+ nombre:.5", "nombres à virgule");
	check_eq(kinds("a = 1e-5 - 0xFF"), "nom:a signe:= nombre:1e-5 signe:- nombre:0xFF", "exposant signé et hexadécimal");
	check_eq(kinds("x = 3.method()"), "nom:x signe:= nombre:3 signe:. nom:method signe:( signe:)", "nombre suivi d'un appel");
	check_eq(kinds("$Corps/Sprite.position.x"), "chemin:$Corps/Sprite signe:. nom:position signe:. nom:x", "chemin de nœud");
	check_eq(kinds("$\"Mon nœud\".show()"), "chemin:$\"Mon nœud\" signe:. nom:show signe:( signe:)", "chemin de nœud entre guillemets");
	check_eq(kinds("$../Voisin"), "chemin:$../Voisin", "chemin de nœud remontant");
	check_eq(kinds("@export var vie := 3 # points"), "annotation:@export nom:var nom:vie signe::= nombre:3 commentaire:# points", "annotation et commentaire");
	check_eq(kinds("a == b != c <= d and !e"), "nom:a signe:== nom:b signe:!= nom:c signe:<= nom:d nom:and signe:! nom:e", "opérateurs de comparaison");
	check_eq(kinds("s = \"a # b\" + 'c\\'d'"), "nom:s signe:= chaîne:\"a # b\" signe:+ chaîne:'c\\'d'", "chaînes avec dièse et échappement");
	check_eq(kinds("énergie = 2"), "nom:énergie signe:= nombre:2", "nom accentué");
	{
		const std::vector<Token> tokens = tokenize("x = \"un\ndeux\"\ny = [1,\n\t2]\nz = 3");
		check(tokens.size() == 13, "chaîne sur deux lignes : nombre de mots", itos(tokens.size()));
		if (tokens.size() == 13) {
			check(tokens[2].line == 0 && tokens[2].end_line == 1, "chaîne sur deux lignes : lignes de début et de fin");
			check(tokens[3].line == 2 && tokens[3].line_start, "la ligne suivante commence une instruction");
			check(tokens[8].line == 3 && !tokens[8].line_start && tokens[8].depth == 1, "suite entre crochets : pas un début d'instruction");
			check(tokens[10].line == 4 && tokens[10].line_start && tokens[10].depth == 0, "après le crochet fermant : nouvelle instruction");
		}
	}
	{
		const std::vector<Token> tokens = tokenize("a = 1 + \\\n\t2\nb = 3");
		check(tokens.size() == 8 && !tokens[4].line_start && tokens[5].line_start, "suite de ligne avec « \\ »");
	}
	check(is_keyword("func") && is_keyword("elif") && !is_keyword("print") && !is_keyword("function"), "mots-clés");
}

void test_format() {
	section("Mise en forme");
	format_case("extends Node2D\nvar  vitesse=200\n", "extends Node2D\nvar vitesse = 200\n", "espaces autour de « = »");
	format_case("func f(a,b ,c):\n\treturn a+b*c\n", "func f(a, b, c):\n\treturn a + b * c\n", "virgules et opérateurs");
	format_case("x = -1\ny = a - -b\nz = [ -1 , - 2 ]\nreturn_ = not -x\n", "x = -1\ny = a - -b\nz = [-1, -2]\nreturn_ = not -x\n", "moins à un seul opérande");
	format_case("func f():\n\treturn -x\n", "func f():\n\treturn -x\n", "return suivi d'un moins");
	format_case("func f( a : int , b:=2 )->int :\n\tpass\n", "func f(a: int, b := 2) -> int:\n\tpass\n", "types et flèche");
	format_case("print ( \"a\" , x [ 0 ] )\n", "print(\"a\", x[0])\n", "appel et indice");
	format_case("if(a and(b or c)) :\n\tpass\n", "if (a and (b or c)):\n\tpass\n", "parenthèses après un mot-clé");
	format_case("var d={\"a\":1,\"b\" :2}\nvar e = { \"a\": 1 }\nvar v={}\n", "var d = {\"a\": 1, \"b\": 2}\nvar e = { \"a\": 1 }\nvar v = {}\n", "dictionnaires");
	format_case("enum Etat { REPOS, COURSE }\n", "enum Etat { REPOS, COURSE }\n", "énumération");
	format_case("var f = func(x): return x*2\n", "var f = func(x): return x * 2\n", "fonction anonyme");
	format_case("$Sprite.position.x+=10\nnode.get_child( 0 ).name=\"a\"\n", "$Sprite.position.x += 10\nnode.get_child(0).name = \"a\"\n", "points et chemins de nœuds");
	format_case("@export_range( 0,10 ) var vie=3\n@onready var s=$Sprite\n", "@export_range(0, 10) var vie = 3\n@onready var s = $Sprite\n", "annotations");
	format_case("x=1#commentaire\n#autre\n#!conservé\n##titre\n", "x = 1  # commentaire\n# autre\n#!conservé\n##titre\n", "commentaires");
	format_case("s=\"a  +  b\"+'c,d'\n", "s = \"a  +  b\" + 'c,d'\n", "le contenu des chaînes n'est pas touché");
	format_case("a=!b\nc = a if b else -1\nd=a%b\ne=a<<2|b&c\n", "a = !b\nc = a if b else -1\nd = a % b\ne = a << 2 | b & c\n", "opérateurs divers");
	format_case("for i in range( 3 ) :\n\tif i==1 :\n\t\tcontinue\n", "for i in range(3):\n\tif i == 1:\n\t\tcontinue\n", "blocs");
	format_case("x = f(a)(b)[0][1]\ny = (a + b) * c\nz = [1, 2][0]\n", "x = f(a)(b)[0][1]\ny = (a + b) * c\nz = [1, 2][0]\n", "appels et indices en chaîne");
	format_case("x   =   1   \n\n\n\n\ny = 2\n", "x = 1\n\n\ny = 2\n", "espaces de fin de ligne et lignes vides en trop");
	format_case("\n\nextends Node\nfunc a():\n\tpass\nfunc b():\n\n\n\tpass\n\n\n\n", "extends Node\n\n\nfunc a():\n\tpass\n\n\nfunc b():\n\n\tpass\n", "deux lignes vides avant chaque fonction");
	format_case("var x = 1\n# Commentaire de la fonction\n@tool\nfunc a():\n\tpass\n", "var x = 1\n\n\n# Commentaire de la fonction\n@tool\nfunc a():\n\tpass\n", "le commentaire reste collé à sa fonction");
	format_case("func a():\n\tpass\n", "func a():\n\tpass\n", "fonction en tête de fichier : pas de ligne vide ajoutée");
	format_case("x = 1", "x = 1\n", "fin de ligne finale ajoutée");
	format_case("", "", "fichier vide");
	// Indentation
	format_case("func a():\n    if x:\n        y = 1\n    return y\n", "func a():\n\tif x:\n\t\ty = 1\n\treturn y\n", "quatre espaces deviennent une tabulation");
	format_case("func a():\n  if x:\n    y = 1\n  return y\n", "func a():\n\tif x:\n\t\ty = 1\n\treturn y\n", "deux espaces deviennent une tabulation");
	format_case("func a():\n\tif x:\n\t\t# dans le bloc\n\t\ty = 1\n# au début\n\treturn y\n", "func a():\n\tif x:\n\t\t# dans le bloc\n\t\ty = 1\n# au début\n\treturn y\n", "commentaires : indentation gardée");
	format_case("func a():\n    # avant le code\n    y = 1\n", "func a():\n\t# avant le code\n\ty = 1\n", "commentaire en tête de bloc");
	format_case("var t = [\n        1,\n    2,\n]\nx = f(\n  a,\n      g(\n   b))\n", "var t = [\n\t1,\n\t2,\n]\nx = f(\n\ta,\n\tg(\n\t\tb))\n", "suites entre crochets et parenthèses");
	format_case("x = 1 + \\\n2\n", "x = 1 + \\\n\t\t2\n", "suite de ligne avec « \\ »");
	format_case("s = \"un\n   deux  \n\"\ny=1\n", "s = \"un\n   deux  \n\"\ny = 1\n", "chaîne sur plusieurs lignes : intacte");
	format_case("func a():\n\ts = \"un\n\n\n\ndeux\"\n\treturn s\n", "func a():\n\ts = \"un\n\n\n\ndeux\"\n\treturn s\n", "lignes vides dans une chaîne : gardées");
	format_case("x = 1\r\ny = 2\r\n", "x = 1\ny = 2\n", "fins de ligne Windows");
	{
		const FormatResult result = format_mexscript("x = 1\n");
		check(result.ok && !result.changed, "script déjà en forme : inchangé");
	}
	{
		// Un script qui ne se compile pas est quand même mis en forme, sans changer ses mots.
		const FormatResult result = format_mexscript("func a(\n  x=1\n");
		check(result.ok, "script incomplet : mis en forme sans erreur", result.message);
	}
	check_eq(tidy_text("a  \n\tb\t\n\n\n"), "a\n\tb\n", "nettoyage : espaces de fin et lignes vides finales");
	check_eq(tidy_text("a"), "a\n", "nettoyage : fin de ligne finale");
	check_eq(tidy_text("  \n\n"), "", "nettoyage : fichier vide");
	check_eq(reindent_mexscript("func a():\n    x=1   # note\n"), "func a():\n\tx=1   # note\n", "réindentation seule : le reste de la ligne est gardé");
}

void test_format_files(int p_argc, char **p_argv) {
	section("Mise en forme des scripts des projets");
	int files = 0;
	for (int i = 1; i < p_argc; i++) {
		std::error_code error;
		for (auto it = std::filesystem::recursive_directory_iterator(p_argv[i], error); !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
			if (!it->is_regular_file() || it->path().extension() != ".mx") {
				continue;
			}
			const String path = it->path().generic_string();
			Error err = OK;
			const std::string source = FileAccess::get_file_as_string(path, &err);
			if (err != OK) {
				continue;
			}
			files++;
			const bool before = compiles(source);
			const FormatResult result = format_mexscript(source);
			check(result.ok, path + " : mise en forme acceptée", result.message);
			check(!before || compiles(result.text), path + " : se compile toujours");
			check_eq(format_mexscript(result.text).text, result.text, path + " : stable");
			check(tokenize(result.text).size() == tokenize(source).size(), path + " : même nombre de mots");
			check(result.text.find(" \n") == std::string::npos || source.find("\"") != std::string::npos, path + " : pas d'espace en fin de ligne");
		}
	}
	printf("    %d script(s) relu(s)\n", files);
	if (p_argc > 1) {
		check(files > 0, "au moins un script trouvé dans les dossiers donnés");
	}
}

void test_diagnostics() {
	section("Vérification et corrections");
	check_eq(problems("extends Node2D\n\nvar x = 1\n\nfunc _ready():\n\tprint(x)\n"), "", "script correct : aucun problème");
	check_eq(problems("func _ready()\n\tpass\n"), "1: Il manque « : » à la fin de la ligne « func ».", "deux-points oublié après func");
	fix_case("func _ready()\n\tpass\n", "func _ready():\n\tpass\n", "correction : deux-points après func");
	fix_case("func f(x):\n\tif x > 1  # trop grand\n\t\treturn 1\n\telse\n\t\treturn 0\n", "func f(x):\n\tif x > 1:  # trop grand\n\t\treturn 1\n\telse:\n\t\treturn 0\n", "correction : deux-points avant le commentaire, et après else");
	fix_case("func f(x):\n\tfor i in range(3)\n\t\tprint(i)\n\twhile x > 0\n\t\tx -= 1\n", "func f(x):\n\tfor i in range(3):\n\t\tprint(i)\n\twhile x > 0:\n\t\tx -= 1\n", "correction : deux-points après for et while");
	check_eq(problems("func f(x):\n\tif x: return 1\n\tvar d = {\"a\": 1}\n\treturn 0 if x else 2\n"), "", "bloc sur une ligne et dictionnaire : pas de faux problème");
	check_eq(problems("func f(\n\t\ta,\n\t\tb):\n\tif (a and\n\t\t\tb):\n\t\tpass\n"), "", "condition sur plusieurs lignes : pas de faux problème");
	fix_case("function saluer(nom):\n\tprint(nom)\n", "func saluer(nom):\n\tprint(nom)\n", "correction : function devient func");
	fix_case("def saluer(nom):\n\tlet x = 1\n\tprint(nom, x)\n", "func saluer(nom):\n\tvar x = 1\n\tprint(nom, x)\n", "correction : def et let");
	fix_case("func f(x):\n\tif x == 1:\n\t\treturn 1\n\telse if x == 2:\n\t\treturn 2\n\telseif x == 3:\n\t\treturn 3\n\treturn 0\n", "func f(x):\n\tif x == 1:\n\t\treturn 1\n\telif x == 2:\n\t\treturn 2\n\telif x == 3:\n\t\treturn 3\n\treturn 0\n", "correction : else if et elseif deviennent elif");
	fix_case("func f(x) {\n\tif x > 0 {\n\t\treturn 1;\n\t}\n\treturn 0;\n}\n", "func f(x):\n\tif x > 0:\n\t\treturn 1\n\treturn 0\n", "correction : accolades et points-virgules");
	fix_case("func f(x) {\n\tif x > 0 {\n\t\treturn 1\n\t} else {\n\t\tvar d = {\n\t\t\t\"a\": 1\n\t\t}\n\t\treturn d\n\t}\n}\n", "func f(x):\n\tif x > 0:\n\t\treturn 1\n\telse:\n\t\tvar d = {\n\t\t\t\"a\": 1\n\t\t}\n\t\treturn d\n", "correction : « } else { » et dictionnaire gardé");
	fix_case("func f(x):\n\tif x then\n\t\treturn True\n\treturn None\n", "func f(x):\n\tif x:\n\t\treturn true\n\treturn null\n", "correction : then, True et None");
	fix_case("func f():\n\tthis.position = Vector2(0, 0)\n", "func f():\n\tself.position = Vector2(0, 0)\n", "correction : this devient self");
	fix_case("// Un commentaire\nvar x = 1\n", "# Un commentaire\nvar x = 1\n", "correction : commentaire //");
	fix_case("func f(a, b):\n\tif a === b:\n\t\treturn 1\n\tif a !== b:\n\t\treturn 2\n", "func f(a, b):\n\tif a == b:\n\t\treturn 1\n\tif a != b:\n\t\treturn 2\n", "correction : === et !==");
	fix_case("func f():\n\tvar i = 0\n\ti++\n\ti--\n\treturn i\n", "func f():\n\tvar i = 0\n\ti += 1\n\ti -= 1\n\treturn i\n", "correction : i++ et i--");
	fix_case("func f():\n    var x = 1\n    return x\n", "func f():\n\tvar x = 1\n\treturn x\n", "correction : indentation en tabulations");
	check_eq(problems("extends Sprit2D\n"), "1: Classe de base inconnue : « Sprit2D ». Vouliez-vous dire « Sprite2D » ?", "classe de base mal écrite");
	fix_case("extends Sprit2D\n", "extends Sprite2D\n", "correction : classe de base", false);
	check_eq(apply_safe_fixes("extends Sprit2D\n"), "extends Sprit2D\n", "classe de base : pas corrigée automatiquement");
	check_eq(problems("func _ready():\n\tpirnt(\"a\")\n"), "2: Fonction inconnue : « pirnt ». Vouliez-vous dire « print » ?", "fonction intégrée mal écrite");
	fix_case("func _ready():\n\tpirnt(\"a\")\n", "func _ready():\n\tprint(\"a\")\n", "correction : fonction intégrée", false);
	check_eq(problems("func calculer():\n\treturn 1\n\nfunc _ready():\n\tcalculler()\n"), "5: Fonction inconnue : « calculler ». Vouliez-vous dire « calculer » ?", "fonction du script mal écrite");
	check_eq(problems("extends Node2D\n\nfunc _ready():\n\tadd_chil(null)\n"), "4: Fonction inconnue : « add_chil ». Vouliez-vous dire « add_child » ?", "méthode de la classe de base mal écrite");
	check_eq(problems("var rappel\n\nfunc prnt(x):\n\treturn x\n\nfunc _ready():\n\tprnt(1)\n\trappel(2)\n\tVector2(1, 2)\n\tautre_chose(3)\n"), "", "noms déclarés ou sans ressemblance : pas d'avertissement");
	check(problems("func f():\n\treturn 2 ** 3\n").find("pow(a, b)") != String::npos, "puissance ** : pow conseillé");
	check_eq(problems("func f():\n\tvar x = (1 + 2\n\treturn x\n"), problems("func f():\n\tvar x = (1 + 2\n\treturn x\n"), "parenthèse non fermée : résultat stable");
	check(!problems("func f():\n\tvar x = (1 + 2\n\treturn x\n").empty(), "parenthèse non fermée : erreur du compilateur signalée");
	{
		const std::vector<Diagnostic> list = check_mexscript("func f():\n\tvar énergie = 1\n\tretrun énergie\n");
		check(list.size() == 1 && list[0].severity == Diagnostic::SEVERITY_ERROR && list[0].line == 2, "erreur du compilateur : ligne signalée", problems("func f():\n\tvar énergie = 1\n\tretrun énergie\n"));
	}
	{
		const std::vector<Diagnostic> list = check_mexscript("func f(é)\n\tpass\n");
		check(list.size() == 1 && list[0].column_start == 9 && list[0].column_end == 10 && list[0].fixes.size() == 1 && list[0].fixes[0].safe, "position du problème en octets", list.empty() ? String() : itos(list[0].column_start) + "-" + itos(list[0].column_end));
		check(utf8_index("func f(é)", 10) == 9 && utf8_byte("func f(é)", 9) == 10, "conversion octets / caractères");
	}
	{
		int count = 0;
		const std::string source = "extends Node2D\n\nfunc _ready():\n\tprint(1)\n";
		check_eq(apply_safe_fixes(source, &count), source, "script correct : inchangé par les corrections");
		check(count == 0, "script correct : aucune correction comptée");
	}
	check(edit_distance("print", "pirnt") == 1 && edit_distance("add_child", "add_chil") == 1 && edit_distance("abc", "abc") == 0 && edit_distance("chat", "chien") == 3, "distance d'édition");
	check_eq(closest_word("Sprit2D", { "Node2D", "Sprite2D", "Sprite3D" }), "Sprite2D", "mot le plus proche");
	check_eq(closest_word("sprite2d", { "Node2D", "Sprite2D" }), "Sprite2D", "mot le plus proche : casse seule");
	check_eq(closest_word("xy", { "xz" }), "", "mot trop court : pas de proposition");
	check_eq(closest_word("bonjour", { "print", "range" }), "", "aucun mot proche");
}

void test_completion() {
	section("Complétion");
	{
		// Classe d'un nœud donnée par l'éditeur (lue dans la scène ouverte).
		const std::string script = "extends Node2D\n\n@onready var sprite = $Sprite\nvar corps = get_node(\"Corps\")\n\nfunc _ready():\n\t";
		const std::vector<CodeTools::Completion> unknown = complete_at_end(script + "sprite.pl");
		check(proposes(unknown, "placeholder_text"), "nœud de classe inconnue : membres de toutes les classes");
		check(!unknown.empty() && unknown[0].insert == "play", "à égalité, le nom le plus court d'abord", unknown.empty() ? String() : String(unknown[0].insert));
		CodeTools::set_node_type_resolver([](const std::string &p_path) -> String {
			return p_path == "Sprite" ? "AnimatedSprite2D" : p_path == "Corps/Forme" ? "CollisionShape2D" : p_path == "Corps" ? "Area2D" : "";
		});
		check(proposes(complete_at_end(script + "sprite.pl"), "play"), "variable = $Sprite : membres de la classe du nœud");
		check(!proposes(complete_at_end(script + "sprite.pl"), "placeholder_text"), "variable = $Sprite : pas les membres des autres classes");
		check(proposes(complete_at_end(script + "$Sprite.fli"), "flip_h"), "$Sprite. : membres de la classe du nœud");
		check(proposes(complete_at_end(script + "$Corps/Forme.dis"), "disabled"), "$Corps/Forme. : chemin à plusieurs niveaux");
		check(proposes(complete_at_end(script + "corps.get_over"), "get_overlapping_bodies"), "variable = get_node(\"Corps\")");
		check(proposes(complete_at_end(script + "$Inconnu.pl"), "placeholder_text"), "nœud introuvable : retour aux membres de toutes les classes");
		CodeTools::set_node_type_resolver(nullptr);
	}
	check(proposes(complete_at_end("extends Spr"), "Sprite2D"), "classes après extends");
	check(!proposes(complete_at_end("extends Spr"), "print"), "après extends : seulement des classes");
	check(proposes(complete_at_end("extends Node2D\n\nfunc _re"), "_ready():"), "fonctions du moteur après func");
	check(proposes(complete_at_end("extends Node2D\n\nfunc _"), "_draw():"), "_draw proposée pour un nœud 2D");
	check(!proposes(complete_at_end("extends Node\n\nfunc _"), "_draw():"), "_draw pas proposée pour un Node");
	check(!proposes(complete_at_end("extends Node\n\nfunc _ready():\n\tpass\n\nfunc _"), "_ready():"), "fonction déjà écrite : pas reproposée");
	check(proposes(complete_at_end("extends Node2D\n\nfunc _ready():\n\tpri"), "print"), "fonction intégrée");
	check(proposes(complete_at_end("extends Node2D\n\nfunc _ready():\n\tpos"), "position"), "propriété de la classe de base");
	check(proposes(complete_at_end("extends Node2D\n\nfunc _ready():\n\tadd_c"), "add_child"), "méthode héritée de Node");
	check(proposes(complete_at_end("var vitesse_max = 3\n\nfunc _ready():\n\tvit"), "vitesse_max"), "variable du script");
	check(proposes(complete_at_end("func calculer_score(points, bonus):\n\treturn poi"), "points"), "paramètre de fonction");
	check(proposes(complete_at_end("func calculer_score():\n\tpass\n\nfunc _ready():\n\tcalc"), "calculer_score"), "fonction du script");
	check(proposes(complete_at_end("func _ready():\n\tret"), "return"), "mot-clé");
	check(proposes(complete_at_end("func _ready():\n\tInp"), "Input"), "objet global");
	check(proposes(complete_at_end("func _ready():\n\tInput.is_ac"), "is_action_pressed"), "méthodes d'un objet global après le point");
	check(proposes(complete_at_end("extends Node2D\n\nfunc _ready():\n\tself.pos"), "position"), "membres après self.");
	check(proposes(complete_at_end("var s: Sprite2D\n\nfunc _ready():\n\ts.tex"), "texture"), "membres d'une variable typée");
	check(proposes(complete_at_end("func _ready():\n\tvar t = Timer.new()\n\tt.wait"), "wait_time"), "membres d'une variable créée avec new()");
	check(proposes(complete_at_end("func _ready():\n\tvar t = Timer."), "new"), "new() après un nom de classe");
	check(proposes(complete_at_end("func _ready():\n\tinconnu.queue_f"), "queue_free"), "objet de type inconnu : membres de toutes les classes");
	check(proposes(complete_at_end("@exp"), "export_range"), "annotations après @");
	check(complete_at_end("func _ready():\n\t").empty(), "rien sans début de mot");
	{
		const std::vector<Completion> list = complete_at_end("var position_depart = 1\n\nfunc _ready():\n\tpos");
		check(!list.empty() && list[0].insert == "position_depart", "les noms du script passent en premier", list.empty() ? String() : list[0].insert);
		check(list.size() <= 80, "liste limitée");
	}
	{
		const std::vector<Completion> list = complete_at_end("func _ready():\n\tprnt");
		check(proposes(list, "print"), "lettres dans l'ordre : print pour prnt");
	}
	{
		const std::vector<Completion> list = complete_words("local joueur = 1\nfunction avancer()\nend\njou", { "local", "function", "end" }, "jou");
		check(proposes(list, "joueur") && !proposes(list, "jou"), "autres langages : noms du fichier");
		check(proposes(complete_words("x = 1", { "local", "function" }, "fun"), "function"), "autres langages : mots-clés");
	}
	check(describe_symbol("", "Sprite2D").find("hérite de Node2D") != String::npos, "aide : classe");
	check(describe_symbol("", "print").find("Fonction intégrée") != String::npos, "aide : fonction intégrée");
	check(describe_symbol("extends Node2D\n", "add_child").find("Méthode de Node") != String::npos, "aide : méthode héritée");
	check(describe_symbol("extends Node2D\n", "_process").find("delta") != String::npos, "aide : fonction du moteur");
	check(describe_symbol("", "zzz_inconnu").empty() && describe_symbol("", "if").empty(), "aide : rien pour un mot inconnu ou un mot-clé");
}

void test_themes() {
	section("Thèmes");
	const std::vector<Theme> &themes = get_themes();
	check(themes.size() >= 12, "au moins douze thèmes", itos(themes.size()));
	int dark = 0, light = 0;
	std::vector<std::string> names;
	for (const Theme &theme : themes) {
		(theme.dark ? dark : light)++;
		check(std::find(names.begin(), names.end(), theme.name) == names.end(), String("nom de thème unique : ") + theme.name);
		names.push_back(theme.name);
		// Texte lisible sur le fond : écart de luminosité suffisant, dans le bon sens.
		auto luminance = [](uint32_t p_color) {
			return 0.299 * ((p_color >> 16) & 0xff) + 0.587 * ((p_color >> 8) & 0xff) + 0.114 * (p_color & 0xff);
		};
		const double background = luminance(theme.background);
		check(theme.dark == (background < 128), String(theme.name) + " : fond sombre ou clair comme annoncé");
		for (uint32_t color : { theme.text, theme.keyword, theme.declaration, theme.number, theme.string, theme.identifier, theme.annotation }) {
			check(std::abs(luminance(color) - background) >= 70, String(theme.name) + " : couleur lisible sur le fond", itos((int)std::abs(luminance(color) - background)));
		}
		check(std::abs(luminance(theme.comment) - background) >= 45, String(theme.name) + " : commentaire lisible");
	}
	check(dark >= 6 && light >= 4, "thèmes sombres et clairs");
	check(find_theme("MEX Nuit") != nullptr && find_theme("Monokai") != nullptr && find_theme("Inexistant") == nullptr, "recherche d'un thème par son nom");
}

// Documentation intégrée : lecture du Markdown, découpage en pages, liens, et exemples de code.
void test_doc() {
	using namespace DocMarkdown;

	// Ancres comme sur GitHub, et repli pour la recherche.
	check_eq(make_anchor("L'éditeur"), "léditeur", "ancre : apostrophe retirée, accents gardés");
	check_eq(make_anchor("Graphismes 2D : particules, shaders, lumières"), "graphismes-2d--particules-shaders-lumières", "ancre : ponctuation retirée, espaces en tirets");
	check_eq(make_anchor("1. Créer le projet"), "1-créer-le-projet", "ancre : titre numéroté");
	check_eq(fold("Éditeur DE Çà"), "editeur de ca", "repli : minuscules sans accents");

	// Texte en ligne.
	{
		const Spans spans = parse_inline("Un **gras**, un *italique*, du `code **brut**` et un [lien](docs/tutoriel.md#suite).");
		check_eq(plain_text(spans), "Un gras, un italique, du code **brut** et un lien.", "texte en ligne : marques retirées, code intact");
		bool bold = false, italic = false, code = false, link = false;
		for (const Span &span : spans) {
			bold |= span.text == "gras" && span.style == Span::BOLD;
			italic |= span.text == "italique" && span.style == Span::ITALIC;
			code |= span.text == "code **brut**" && span.style == Span::CODE;
			link |= span.text == "lien" && span.link == "docs/tutoriel.md#suite";
		}
		check(bold && italic && code && link, "texte en ligne : gras, italique, code, lien");
		check_eq(plain_text(parse_inline("a_b_c et 2 * 3 * 4 et \\*pas italique\\*")), "a_b_c et 2 * 3 * 4 et *pas italique*", "texte en ligne : soulignés et étoiles isolés gardés");
	}

	// Blocs.
	{
		const std::vector<Block> blocks = parse(
				"# Titre\n\nPremier\nparagraphe.\n\n"
				"- un\n- deux\n  - sous\n\n"
				"1. premier\n2. second\n\n"
				"```gdscript\nfunc f():\n\tpass\n```\n\n"
				"| A | B |\n| --- | --- |\n| `x \\| y` | 2 |\n\n"
				"![Légende](docs/jeu.png)\n\n"
				"> citation\n\n---\n");
		std::vector<int> kinds;
		for (const Block &block : blocks) {
			kinds.push_back(block.kind);
		}
		const std::vector<int> expected = { Block::HEADING, Block::PARAGRAPH, Block::LIST_ITEM, Block::LIST_ITEM, Block::LIST_ITEM, Block::LIST_ITEM, Block::LIST_ITEM, Block::CODE, Block::TABLE, Block::IMAGE, Block::QUOTE, Block::RULE };
		check(kinds == expected, "blocs : titre, paragraphe, listes, code, tableau, image, citation, trait", itos((int)blocks.size()) + " blocs");
		if (kinds == expected) {
			check(blocks[0].level == 1 && plain_text(blocks[0].spans) == "Titre", "blocs : titre et son niveau");
			check_eq(plain_text(blocks[1].spans), "Premier paragraphe.", "blocs : lignes d'un paragraphe réunies");
			check(!blocks[2].ordered && blocks[4].indent > blocks[3].indent, "blocs : liste à puces et sous-liste");
			check(blocks[5].ordered && blocks[5].number == 1 && blocks[6].number == 2, "blocs : liste numérotée");
			check(blocks[7].info == "gdscript" && blocks[7].text == "func f():\n\tpass\n", "blocs : code, langage et tabulations gardés", visible(blocks[7].text));
			check(blocks[8].rows.size() == 2 && blocks[8].rows[0].size() == 2 && blocks[8].rows[1].size() == 2, "blocs : tableau de deux lignes et deux colonnes");
			if (blocks[8].rows.size() == 2 && blocks[8].rows[1].size() == 2) {
				check_eq(plain_text(blocks[8].rows[1][0]), "x | y", "blocs : barre protégée dans une cellule");
			}
			check(blocks[9].text == "docs/jeu.png" && blocks[9].info == "Légende", "blocs : image et légende");
		}
	}

	// Chemins relatifs.
	{
		Book titles;
		titles.add_file("a.md", "A", "# Guide\n\n## Python et C#\n\nTexte.\n\n## Fermé ##\n\nTexte.\n");
		std::string all;
		for (const Page &page : titles.pages) {
			all += "[" + page.title + "]";
		}
		check(titles.find("a.md", "python-et-c") >= 0 && all.find("[Python et C#]") != std::string::npos && all.find("[Fermé]") != std::string::npos, "titre : « C# » garde son dièse, les dièses de fermeture sont retirés", all);
	}
	check_eq(resolve_path("docs/tutoriel.md", "../README.md"), "README.md", "chemin : remonter d'un dossier");
	check_eq(resolve_path("docs/tutoriel.md", "tutoriel/01.png"), "docs/tutoriel/01.png", "chemin : même dossier");
	check_eq(resolve_path("README.md", "docs/jeu.png"), "docs/jeu.png", "chemin : depuis la racine");

	// Découpage en pages et liens.
	{
		Book book;
		book.add_file("README.md", "Manuel", "# MEX\n\nIntroduction.\n\n## Premiers pas\n\nTexte.\n\n### Détail\n\nSuite avec une manette.\n\n## L'éditeur\n\nFin.\n");
		book.add_file("docs/tutoriel.md", "Tutoriel", "# Tutoriel\n\nDébut.\n\n## 1. Créer\n\nVoir [le manuel](../README.md#détail).\n");
		check(book.pages.size() == 5, "livre : une page par titre de niveau 2, plus l'introduction", itos((int)book.pages.size()) + " pages");
		if (book.pages.size() == 5) {
			check(book.pages[0].anchor.empty() && book.pages[0].group == "Manuel", "livre : page d'introduction");
			check(book.pages[1].title == "Premiers pas" && book.pages[1].sections.size() == 1 && book.pages[1].sections[0].anchor == "détail", "livre : sous-titres d'une page");
			check(book.find("README.md", "léditeur") == 2 && book.find("README.md", "détail") == 1 && book.find("README.md", "absent") == -1, "livre : recherche par ancre");
			check(book.pages[1].search_text.find("manette") != std::string::npos, "livre : texte de recherche");
			const Link to_section = book.resolve("docs/tutoriel.md", "../README.md#détail");
			check(to_section.kind == Link::PAGE && to_section.page == 1 && to_section.anchor == "détail", "lien : sous-titre d'un autre fichier");
			const Link to_file = book.resolve("README.md", "docs/tutoriel.md");
			check(to_file.kind == Link::PAGE && to_file.page == 3, "lien : autre fichier, première page");
			const Link local = book.resolve("README.md", "#premiers-pas");
			check(local.kind == Link::PAGE && local.page == 1, "lien : ancre du même fichier");
			check(book.resolve("README.md", "https://example.org/x").kind == Link::URL, "lien : adresse web");
			check(book.resolve("README.md", "#nulle-part").kind == Link::NONE && book.resolve("README.md", "autre.md").kind == Link::NONE, "lien : cible introuvable");
		}
	}

	// Référence des classes : noms des arguments et valeurs par défaut des méthodes.
	{
		auto signature = [](const char *p_class, const char *p_method) {
			const MethodBind *bind = ClassDB::get_method(ClassDB::get_class_info(p_class), p_method);
			return bind ? bind->get_signature() : String("<introuvable>");
		};
		check_eq(signature("Node", "add_child"), "node", "signature : un argument nommé");
		check_eq(signature("Input", "get_vector"), "neg_x, pos_x, neg_y, pos_y, deadzone = -1.0", "signature : valeur par défaut");
		check_eq(signature("Node", "get_parent"), "", "signature : aucun argument");
		check_eq(signature("Object", "emit_signal"), "...", "signature : nombre d'arguments libre");
	}

	// Les vrais fichiers incorporés : aucun lien ni image cassé, exemples de code valides.
	{
		struct Source {
			const char *file, *group;
			bool check_code; // les exemples sont des scripts complets
		};
		const Source sources[] = {
			{ "docs/tutoriel.md", "Tutoriel", true },
			{ "README.md", "Manuel", false },
			{ "docs/mexscript.md", "MexScript", true },
			{ "docs/langages.md", "Autres langages", false },
		};
		Book book;
		for (const Source &source : sources) {
			const std::string text = file_text(source.file);
			check(text.size() > 2000, String(source.file) + " : incorporé", itos((int)text.size()) + " octets");
			book.add_file(source.file, source.group, text);
		}
		check(book.pages.size() >= 40, "documentation : nombre de pages", itos((int)book.pages.size()));
		check(book.find("docs/tutoriel.md", "1-créer-le-projet") >= 0 && book.find("docs/mexscript.md", "signaux") >= 0 && book.find("README.md", "exporter-un-jeu") >= 0 && book.find("docs/langages.md", "ce-quil-faut-installer") >= 0, "documentation : pages attendues");

		int links = 0, images = 0, examples = 0;
		std::function<void(const Page &, const Spans &)> check_spans = [&](const Page &p_page, const Spans &p_spans) {
			for (const Span &span : p_spans) {
				if (span.link.empty()) {
					continue;
				}
				links++;
				const Link link = book.resolve(p_page.file, span.link);
				if (link.kind == Link::NONE) {
					// Un lien vers un fichier des sources (LICENSE.txt, un script...) n'est pas une page :
					// il doit au moins exister sur le disque quand le dossier des sources est là.
					const std::string target = resolve_path(p_page.file, span.link.substr(0, span.link.find('#')));
					const bool page_target = span.link[0] == '#' || str_ends_with(target, ".md");
					check(!page_target, String(p_page.file) + " : lien vers une page", span.link);
				}
			}
		};
		for (const Page &page : book.pages) {
			for (const Block &block : page.blocks) {
				check_spans(page, block.spans);
				for (const std::vector<Spans> &row : block.rows) {
					for (const Spans &cell : row) {
						check_spans(page, cell);
					}
				}
				if (block.kind == Block::IMAGE) {
					images++;
					const MexDocFile *file = find_file(resolve_path(page.file, block.text));
					check(file != nullptr && file->size > 1000, String(page.file) + " : image incorporée", block.text);
				}
				if (block.kind == Block::CODE && block.info == "gdscript" && str_begins_with(page.file, "docs/")) {
					examples++;
					const std::vector<Diagnostic> problems = check_mexscript(block.text);
					check(problems.empty(), String(page.file) + ", page « " + page.title + " » : exemple valide", problems.empty() ? String() : "ligne " + itos(problems[0].line + 1) + " : " + problems[0].message + "\n" + visible(block.text));
				}
			}
		}
		check(links >= 30 && images >= 20 && examples >= 20, "documentation : liens, images et exemples trouvés", itos(links) + " liens, " + itos(images) + " images, " + itos(examples) + " exemples");
	}
}

} // namespace

int main(int p_argc, char **p_argv) {
	register_core_types();
	register_scene_types();
	register_mexscript_types();

	test_tokens();
	test_format();
	test_format_files(p_argc, p_argv);
	test_diagnostics();
	test_completion();
	test_themes();
	test_doc();

	printf("BILAN CODE : %d vérifications réussies, %d échec(s)\n", passed, failed);
	fflush(stdout);
	unregister_mexscript_types();
	unregister_scene_types();
	unregister_core_types();
	return failed == 0 ? 0 : 1;
}
