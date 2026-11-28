// Langues de l'interface de l'éditeur.
//
// Le texte de l'éditeur est écrit en français dans le code. Une langue est un fichier texte
// « français <tabulation> traduction » ; à l'affichage, ImGui demande la traduction de chaque
// texte (voir GImGuiMexTranslate dans thirdparty/imgui/imgui.cpp). Un texte absent du fichier
// reste en français : une traduction peut être partielle et complétée peu à peu.
//
// Les langues livrées sont dans editor/langues/ (incorporées à l'éditeur). On peut en ajouter
// sans recompiler : un fichier <code>.txt dans le dossier « langues » à côté de l'éditeur ou
// dans le dossier de préférences de MEX.
#pragma once

#include "core/string/ustring.h"

#include <vector>

namespace EditorI18n {

struct Language {
	String code; // « en », « es »... ; « fr » : langue d'origine
	String name; // nom dans la langue elle-même
	String source; // « incorporée » ou chemin du fichier
	int count = 0; // nombre de textes traduits
	bool cjk = false; // a besoin d'une police chinoise, japonaise ou coréenne du système
};

// Recense les langues : incorporées, puis fichiers des dossiers donnés (ils remplacent une
// langue incorporée de même code).
void scan(const std::vector<String> &p_dirs);
const std::vector<Language> &get_languages();
// Active une langue (« fr » : aucune traduction). Faux si elle est inconnue.
bool set_language(const String &p_code);
String get_language();
// Code de la langue du système si elle est disponible, sinon « fr ».
String detect_system_language();
// Traduction d'un texte assemblé par le code (les textes passés tels quels à ImGui n'en ont
// pas besoin). Renvoie le texte d'origine s'il n'est pas traduit.
String tr(const String &p_text);
// Police du système capable d'afficher la langue courante (chinois...), ou vide.
String find_system_font();
// Écrit le modèle de traduction (tous les textes connus, traduction vide) ; faux en cas d'échec.
bool write_template(const String &p_path);

} // namespace EditorI18n

// Raccourci pour les textes construits par le code : TR("Fichier : ") + nom.
#define TR(m_text) EditorI18n::tr(m_text)
