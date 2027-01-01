// Pont vers les langages installés sur l'ordinateur : Lua, JavaScript (Node.js), Python et C#.
//
// MEX n'embarque aucun de ces langages. Pour un script .lua, .js, .py ou .cs, il lance le
// programme installé (lua, node, python, ou le compilateur C# puis le programme obtenu) avec
// un petit fichier d'aide (modules/pont/aides), et échange avec lui des lignes JSON : MEX
// demande « appelle _process sur tel nœud », le script répond, et entre-temps il peut lire ou
// changer des propriétés et appeler des méthodes des nœuds. Un seul programme par langage
// sert tous les scripts du jeu.
#pragma once

#include "core/io/resource_loader.h"
#include "core/object/script_language.h"

namespace Pont {

enum Language {
	LANG_LUA,
	LANG_JAVASCRIPT,
	LANG_PYTHON,
	LANG_CSHARP,
	LANG_MAX,
};

struct LanguageInfo {
	const char *name; // « Lua »
	const char *extension; // « lua »
	const char *tool_key; // clé du réglage de l'emplacement : « lua », « node », « python », « csc »
	const char *tool_name; // ce qu'il faut installer, pour les messages
	const char *install_hint; // où le trouver
};
const LanguageInfo &get_language_info(Language p_language);
// Langage d'une extension ou d'un chemin de fichier ; -1 si ce n'est pas un langage du pont.
int find_language(const String &p_path_or_extension);

// Outil trouvé sur cet ordinateur pour un langage.
struct Tool {
	bool found = false;
	String program; // interpréteur : lua, node, python, mono (vide pour C# sous Windows)
	String compiler; // C# seulement : csc ou mcs
	String version; // texte affiché
	String problem; // pourquoi il n'est pas utilisable
};
// La recherche n'est faite qu'une fois ; p_refresh la refait (après une installation).
const Tool &get_tool(Language p_language, bool p_refresh = false);

// Emplacement imposé par l'utilisateur (fichier outils.cfg du dossier de MEX) ; vide : recherche
// automatique. Clés : lua, node, python, csc, mono. Les variables d'environnement MEX_LUA,
// MEX_NODE, MEX_PYTHON, MEX_CSC et MEX_MONO passent avant.
String get_tool_setting(const String &p_key);
void set_tool_setting(const String &p_key, const String &p_program);

struct Description {
	bool valid = false;
	String base = "Node"; // classe de MEX que le script étend
	std::vector<String> methods;
	std::vector<std::pair<String, Variant>> exports; // variables réglables dans l'inspecteur
	std::vector<String> signals;
	String error;
	int error_line = 0; // à partir de 1 ; 0 : inconnue
	bool tool_missing = false;
	// Le fichier est correct mais ne décrit pas un script de nœud : c'est un module, chargé
	// par d'autres scripts (require, import) ou, en C#, une classe compilée avec les autres.
	bool not_a_script = false;
};
// Vérifie un script sans lancer le jeu (pour l'éditeur) : le fait charger par l'outil du
// langage, ce qui signale les erreurs de syntaxe. Le code hors des fonctions est exécuté.
bool describe(Language p_language, const String &p_path, const String &p_source, Description &r_description);

// Arrête les programmes lancés pour le jeu (à la fin de chaque partie).
void stop_all();
// Modèle de script proposé par l'éditeur.
String get_template(Language p_language, const String &p_base_class, const String &p_file_name);
// Dossier où MEX écrit ses fichiers d'aide et les programmes C# compilés.
String get_work_dir();
// Remet à zéro ce qui a été compilé ou mis de côté (essais).
void clear_caches();

} // namespace Pont

class PontHost;
class PontScriptInstance;

class PontScript : public Script {
	GDCLASS(PontScript, Script)
	friend class PontScriptInstance;
	friend class PontHost;

	Pont::Language language = Pont::LANG_LUA;
	String source;
	String script_path;
	Pont::Description description;
	int number = 0; // numéro du script auprès du programme du langage
	uint64_t loaded_generation = 0; // programme du jeu dans lequel le script est chargé
	bool warned = false;

protected:
	static void _bind_methods() {}

public:
	void set_language(Pont::Language p_language) { language = p_language; }
	Pont::Language get_language() const { return language; }
	void set_script_path(const String &p_path) { script_path = p_path; }
	String get_script_path() const { return script_path; }
	const Pont::Description &get_description() const { return description; }
	String get_error_message() const { return description.error; }
	int get_error_line() const { return description.error_line; }

	virtual ScriptInstance *instance_create(Object *p_owner) override;
	virtual String get_source_code() const override { return source; }
	virtual void set_source_code(const String &p_code) override { source = p_code; }
	virtual Error reload() override;
	virtual bool is_valid() const override { return description.valid; }
	virtual String get_instance_base_type() const override { return description.base; }
	virtual bool has_method(const String &p_method) const override;
	virtual bool has_script_signal(const String &p_signal) const override;
	virtual void get_script_signal_list(std::vector<MethodInfo> *p_list) const override;
	virtual void get_script_property_list(std::vector<PropertyInfo> *p_list) const override;
	virtual bool get_property_default_value(const String &p_name, Variant &r_value) const override;

	PontScript();
};

class ResourceFormatLoaderPont : public ResourceFormatLoader {
public:
	virtual void get_recognized_extensions(std::vector<String> *p_extensions) const override;
	virtual String get_resource_type(const String &p_path) const override { return "PontScript"; }
	virtual Ref<Resource> load(const String &p_path, Error *r_error) override;
};

// Fichiers d'aide incorporés (produits par cmake/embarquer_pont.cmake).
struct PontAide {
	const char *name;
	const unsigned char *data;
	unsigned int size;
};
extern const PontAide PONT_AIDES[];

void register_pont_types();
void unregister_pont_types();
