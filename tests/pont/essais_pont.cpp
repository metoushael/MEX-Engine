// Essais du pont vers Lua, JavaScript, Python et C# sans lancer de jeu : recherche des
// outils, vérification d'un script (description, erreurs et leur numéro de ligne), script
// qui ne répond plus, outil absent. Usage : mex-essais-pont <tests/pont>
// Un langage dont l'outil n'est pas installé est signalé « ABSENT » et n'est pas compté.
#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/os/process.h"
#include "core/register_core_types.h"
#include "core/string/ustring.h"
#include "modules/mexscript/mexscript.h"
#include "modules/pont/pont.h"
#include "scene/register_scene_types.h"

#include <cstdio>
#include <cstdlib>

namespace {

int passed = 0;
int failed = 0;

void check(bool p_ok, const String &p_name, const String &p_detail = String()) {
	if (p_ok) {
		passed++;
		printf("OK     %s\n", p_name.c_str());
	} else {
		failed++;
		printf("ECHEC  %s%s%s\n", p_name.c_str(), p_detail.empty() ? "" : " : ", p_detail.c_str());
	}
	fflush(stdout);
}

void set_env(const char *p_name, const char *p_value) {
#ifdef _WIN32
	_putenv_s(p_name, p_value ? p_value : "");
#else
	if (p_value) {
		setenv(p_name, p_value, 1);
	} else {
		unsetenv(p_name);
	}
#endif
}

bool has(const std::vector<String> &p_list, const String &p_value) {
	return std::find(p_list.begin(), p_list.end(), p_value) != p_list.end();
}

struct Sample {
	const char *file; // script témoin du dossier d'essais
	const char *other; // nom d'un fichier qui n'existe pas, pour les textes d'essai
	const char *syntax_error; // erreur de syntaxe à la ligne 3
	const char *runtime_error; // erreur pendant le chargement, à la ligne 2
	const char *wrong_shape; // script correct, mais sans ce que MEX attend
	const char *unknown_base;
	const char *endless; // ne finit jamais
};

const Sample SAMPLES[Pont::LANG_MAX] = {
	{ "res://temoin.lua", "res://essai_texte.lua",
			"local T = {}\nfunction T:a() end\nlocal x = = 2\nreturn T\n",
			"local rien = nil\nlocal y = rien.champ\nreturn {}\n",
			"local x = 1\n",
			"return { extends = \"ClasseInconnue\" }\n",
			"while true do end\n" },
	{ "res://temoin.js", "res://essai_texte.js",
			"class T {\n\ta() {}\n\tb() { return = 2; }\n}\nmodule.exports = T;\n",
			"const rien = null;\nconst y = rien.champ;\nmodule.exports = class {};\n",
			"const x = 1;\n",
			"class T { static extends = \"ClasseInconnue\"; }\nmodule.exports = T;\n",
			"for (;;) {}\n" },
	{ "res://temoin.py", "res://essai_texte.py",
			"class T(Script):\n    pass\nx = = 2\n",
			"rien = None\ny = rien.champ\n",
			"x = 1\n",
			"class T(Script):\n    extends = \"ClasseInconnue\"\n",
			"while True:\n    pass\n" },
	{ "res://Temoin.cs", "res://EssaiTexte.cs",
			"using Mex;\npublic class EssaiTexte : NodeScript {\n\tpublic void a() { int x = = 2; }\n}\n",
			"using Mex;\npublic class EssaiTexte : NodeScript {\n\tpublic EssaiTexte() { string s = null; Print(s.Length); }\n}\n",
			"public class AutreNom { }\n",
			"using Mex;\n[Extends(\"ClasseInconnue\")]\npublic class EssaiTexte : NodeScript { }\n",
			"using Mex;\npublic class EssaiTexte : NodeScript {\n\tpublic EssaiTexte() { while (true) { } }\n}\n" },
};

void test_channel() {
	// Programme inexistant : pas de démarrage, pas de blocage.
	Process::Channel channel;
	check(!channel.start("programme-qui-n-existe-pas-mex", {}), "canal : un programme introuvable ne démarre pas");
	check(!channel.is_open(), "canal : fermé après un échec");
	String line;
	check(!channel.read_line(line, 50), "canal : lire un canal fermé rend la main");
	check(!channel.write_line("x"), "canal : écrire dans un canal fermé échoue sans planter");
}

void test_language(Pont::Language p_language) {
	const Pont::LanguageInfo &info = Pont::get_language_info(p_language);
	const String name = info.name;
	const Sample &sample = SAMPLES[p_language];
	const Pont::Tool &tool = Pont::get_tool(p_language);
	if (!tool.found) {
		printf("ABSENT %s : %s\n", info.name, tool.problem.c_str());
		Pont::Description description;
		check(!Pont::describe(p_language, sample.file, FileAccess::get_file_as_string(sample.file), description) && description.tool_missing,
				name + " absent : la vérification le dit");
		check(description.error.find(info.tool_name) != String::npos && description.error.find("Aide > Langages de script") != String::npos,
				name + " absent : le message dit quoi installer", description.error);
		return;
	}
	printf("OUTIL  %s : %s (%s)\n", info.name, tool.version.c_str(), (tool.compiler.empty() ? tool.program : tool.compiler).c_str());

	Pont::Description d;
	const bool ok = Pont::describe(p_language, sample.file, FileAccess::get_file_as_string(sample.file), d);
	check(ok && d.valid, name + " : le script témoin est accepté", d.error);
	check(d.base == "Node2D", name + " : classe de base lue", d.base);
	check(has(d.methods, "_ready") && has(d.methods, "_process") && has(d.methods, "additionner") && !has(d.methods, "vitesse"), name + " : méthodes lues");
	bool speed = false, label = false;
	for (const auto &entry : d.exports) {
		speed = speed || (entry.first == "vitesse" && entry.second.get_type() == Variant::FLOAT && entry.second.as_float() == 200.0);
		label = label || (entry.first == "nom" && entry.second.get_type() == Variant::STRING && entry.second.as_string() == "témoin");
	}
	check(d.exports.size() == 2 && speed && label, name + " : variables exportées, types et valeurs par défaut");
	check(d.signals.size() == 1 && d.signals[0] == "fini", name + " : signal lu");

	check(!Pont::describe(p_language, sample.other, sample.syntax_error, d) && !d.valid, name + " : erreur de syntaxe refusée");
	check(d.error_line == 3, name + " : ligne de l'erreur de syntaxe", itos(d.error_line) + " / " + d.error);
	check(!d.error.empty() && d.error.find(sample.other) != String::npos, name + " : le message cite le fichier", d.error);

	const bool runtime_ok = Pont::describe(p_language, sample.other, sample.runtime_error, d);
	check(!runtime_ok && !d.error.empty(), name + " : erreur pendant le chargement signalée", d.error);
	check(d.error_line == (p_language == Pont::LANG_CSHARP ? 3 : 2), name + " : ligne de l'erreur de chargement", itos(d.error_line) + " / " + d.error);

	check(!Pont::describe(p_language, sample.other, sample.wrong_shape, d) && !d.error.empty(), name + " : script sans classe ou table refusé", d.error);
	check(d.not_a_script, name + " : ce refus désigne un module, pas une erreur du script", d.error);
	Pont::describe(p_language, sample.other, sample.syntax_error, d);
	check(!d.not_a_script, name + " : une erreur de syntaxe n'est pas prise pour un module", d.error);
	check(!Pont::describe(p_language, sample.other, sample.unknown_base, d) && d.error.find("ClasseInconnue") != String::npos, name + " : classe de base inconnue refusée", d.error);

	check(!Pont::describe(p_language, sample.other, sample.endless, d) && d.error.find("ne répond plus") != String::npos, name + " : script sans fin arrêté après le délai", d.error);
	check(Pont::describe(p_language, sample.file, FileAccess::get_file_as_string(sample.file), d), name + " : la vérification remarche ensuite", d.error);

	const String model_path = p_language == Pont::LANG_CSHARP ? String("res://MonScript.cs") : String("res://mon_script.") + info.extension;
	const String model = Pont::get_template(p_language, "Sprite2D", model_path);
	check(Pont::describe(p_language, model_path, model, d) && d.base == "Sprite2D" && has(d.methods, "_process"), name + " : le modèle de script proposé est valide", d.error);
	check(d.exports.size() == 1 && d.exports[0].first == "vitesse" && d.exports[0].second.get_type() == Variant::FLOAT, name + " : le modèle exporte « vitesse »");
}

void test_missing_tool() {
	set_env("MEX_LUA", "/dossier/qui/n/existe/pas/lua");
	const Pont::Tool &tool = Pont::get_tool(Pont::LANG_LUA, true);
	check(!tool.found && !tool.problem.empty(), "outil imposé introuvable : signalé", tool.problem);
	Pont::Description d;
	check(!Pont::describe(Pont::LANG_LUA, "res://temoin.lua", "return {}", d) && d.tool_missing, "outil imposé introuvable : pas de vérification");
	Ref<Resource> script = ResourceLoader::load("res://temoin.lua", nullptr, true);
	check(script.is_valid() && Object::cast_to<PontScript>(script.ptr()) && !Object::cast_to<PontScript>(script.ptr())->is_valid(), "outil absent : le script se charge quand même, non valide");
	set_env("MEX_LUA", nullptr);
	Pont::get_tool(Pont::LANG_LUA, true);
}

} // namespace

int main(int p_argc, char **p_argv) {
	set_env("MEX_PONT_DELAI", "2500");
	register_core_types();
	register_scene_types();
	register_mexscript_types();
	register_pont_types();
	if (p_argc < 2 || ProjectSettings::get_singleton()->setup(p_argv[1]) != OK) {
		printf("Usage : mex-essais-pont <dossier tests/pont>\n");
		return 2;
	}
	check(Pont::find_language("res://a/b.LUA") == Pont::LANG_LUA && Pont::find_language("js") == Pont::LANG_JAVASCRIPT && Pont::find_language("x.py") == Pont::LANG_PYTHON && Pont::find_language("X.cs") == Pont::LANG_CSHARP && Pont::find_language("x.mx") == -1, "langage d'après l'extension");
	test_channel();
	for (int i = 0; i < Pont::LANG_MAX; i++) {
		test_language((Pont::Language)i);
	}
	test_missing_tool();

	printf("BILAN PONT : %d vérifications réussies, %d échec(s)\n", passed, failed);
	fflush(stdout);
	unregister_pont_types();
	unregister_mexscript_types();
	unregister_scene_types();
	unregister_core_types();
	return failed == 0 ? 0 : 1;
}
