// Langages reconnus par l'éditeur de code : coloration, commentaires, mots-clés.
#pragma once

#include "core/string/ustring.h"

#include "TextEditor.h"

#include <vector>

namespace CodeLanguages {

// Enregistre les langages (une seule fois).
void register_all();
// Langage d'un fichier d'après son extension ; nullptr : texte simple.
const TextEditor::Language *for_path(const String &p_path);
// Nom affiché du langage d'un fichier (« MexScript », « Lua », « Texte »...).
String name_for(const TextEditor::Language *p_language);
// Extensions de fichiers ouverts par l'éditeur de code, sans le point.
bool is_text_extension(const String &p_extension);
// Mots-clés d'un langage, pour la complétion.
std::vector<std::string> keywords_of(const TextEditor::Language *p_language);
const TextEditor::Language *mexscript();

} // namespace CodeLanguages
