// Éditeur de code intégré (espace « Script ») : onglets, coloration, thèmes, complétion,
// vérification en direct avec corrections, mise en forme, recherche et remplacement.
// Le widget de texte vient de thirdparty/imguicolortextedit ; la logique (mise en forme,
// vérification, complétion, thèmes) est dans editor_code_tools.cpp.
#include "editor_node.h"

#include "editor_code_languages.h"
#include "editor_code_tools.h"

#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/io/resource.h"
#include "core/object/class_db.h"
#include "core/string/ustring.h"
#include "modules/mexscript/mexscript.h"
#include "modules/mexscript/mexscript_parser.h"
#include "scene/main/node.h"

#include "editor_ui.h"

#include "TextEditor.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>

using CodeTools::Diagnostic;

// Un fichier ouvert dans l'éditeur de code.
struct ScriptDocument {
	int id = 0;
	String path;
	TextEditor editor;
	TextEditor::AutoCompleteConfig autocomplete;
	const TextEditor::Language *language = nullptr;
	bool mexscript = false;
	int pont_language = -1; // Lua, JavaScript, Python, C# : vérifié par l'outil installé, à l'enregistrement
	String saved_error; // erreur signalée par cet outil au dernier enregistrement
	int saved_error_line = 0;
	bool dirty = false;
	uint64_t mtime = 0;
	int version = 0; // augmente à chaque modification du texte
	int checked_version = -1;
	double changed_at = 0.0;
	std::vector<Diagnostic> diagnostics;
	int errors = 0;
	int warnings = 0;
	bool want_focus = true;
	std::string settings; // réglages appliqués, pour ne les refaire que s'ils changent
	ImVec2 rect_min, rect_max; // rectangle du texte à l'image précédente
};

namespace {

int next_document_id = 1;

ImU32 rgb(uint32_t p_color, int p_alpha = 255) {
	return IM_COL32((p_color >> 16) & 0xff, (p_color >> 8) & 0xff, p_color & 0xff, p_alpha);
}

uint32_t mix(uint32_t p_a, uint32_t p_b, float p_t) {
	uint32_t out = 0;
	for (int shift = 0; shift <= 16; shift += 8) {
		const float a = (float)((p_a >> shift) & 0xff), b = (float)((p_b >> shift) & 0xff);
		out |= (uint32_t)std::clamp(a + (b - a) * p_t, 0.0f, 255.0f) << shift;
	}
	return out;
}

uint32_t to_rgb(const Color &p_color) {
	auto channel = [](float p_value) { return (uint32_t)std::clamp(p_value * 255.0f + 0.5f, 0.0f, 255.0f); };
	return (channel(p_color.r) << 16) | (channel(p_color.g) << 8) | channel(p_color.b);
}

TextEditor::Palette make_palette(const CodeTools::Theme &p_theme) {
	typedef TextEditor::Color C;
	TextEditor::Palette palette = TextEditor::GetDarkPalette();
	auto set = [&](C p_slot, ImU32 p_color) { palette[(size_t)p_slot] = p_color; };
	set(C::text, rgb(p_theme.text));
	set(C::keyword, rgb(p_theme.keyword));
	set(C::declaration, rgb(p_theme.declaration));
	set(C::number, rgb(p_theme.number));
	set(C::string, rgb(p_theme.string));
	set(C::punctuation, rgb(p_theme.punctuation));
	set(C::preprocessor, rgb(p_theme.annotation));
	set(C::identifier, rgb(p_theme.text));
	set(C::qualifiedSeparator, rgb(p_theme.punctuation));
	set(C::comment, rgb(p_theme.comment));
	set(C::background, rgb(p_theme.background));
	set(C::cursor, rgb(p_theme.cursor));
	set(C::selection, rgb(p_theme.selection));
	set(C::whitespace, rgb(mix(p_theme.background, p_theme.text, 0.25f)));
	set(C::matchingBracketBackground, rgb(mix(p_theme.background, p_theme.text, 0.2f)));
	set(C::matchingBracketActive, rgb(mix(p_theme.background, p_theme.text, 0.55f)));
	set(C::matchingBracketLevel1, rgb(p_theme.dark ? 0xffd700 : 0x0431fa));
	set(C::matchingBracketLevel2, rgb(p_theme.dark ? 0xda70d6 : 0x319331));
	set(C::matchingBracketLevel3, rgb(p_theme.dark ? 0x179fff : 0x7b3814));
	set(C::matchingBracketError, rgb(p_theme.dark ? 0xff5c5c : 0xd1242f));
	set(C::lineNumber, rgb(p_theme.line_number));
	set(C::currentLineNumber, rgb(p_theme.text));
	set(C::currentLineHighlight, rgb(p_theme.current_line));
	set(C::currentLineHighlightBorder, rgb(p_theme.current_line));
	set(C::customColor1, rgb(p_theme.identifier)); // classes et noms connus du moteur
	set(C::customColor2, rgb(p_theme.annotation)); // appels de fonctions
	return palette;
}

// Remplace tout le texte sans perdre le curseur ni la position de défilement ; annulable.
void replace_text(ScriptDocument *p_doc, const std::string &p_text) {
	const TextEditor::DocPos cursor = p_doc->editor.GetMainCursorPosition();
	const size_t top = p_doc->editor.VisPos2DocPos(TextEditor::VisPos(p_doc->editor.GetFirstVisibleRow(), 0)).line;
	p_doc->editor.ReplaceAllText(p_text);
	p_doc->editor.SetCursor(cursor);
	p_doc->editor.ScrollToLine(top, TextEditor::Scroll::alignTop);
}

// Premier nœud de la scène qui porte le script p_path.
Node *find_script_owner(Node *p_node, const String &p_path) {
	if (!p_node) {
		return nullptr;
	}
	if (Resource *script = Object::cast_to<Resource>(p_node->get_script().as_object())) {
		if (script->get_path() == p_path) {
			return p_node;
		}
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		if (Node *found = find_script_owner(p_node->get_child(i), p_path)) {
			return found;
		}
	}
	return nullptr;
}

String severity_label(const ScriptDocument *p_doc) {
	if (p_doc->errors == 0 && p_doc->warnings == 0) {
		return p_doc->diagnostics.empty() ? String("Aucun problème") : itos((int64_t)p_doc->diagnostics.size()) + " remarque(s)";
	}
	String label;
	if (p_doc->errors) {
		label += itos(p_doc->errors) + (p_doc->errors > 1 ? " erreurs" : " erreur");
	}
	if (p_doc->warnings) {
		label += String(label.empty() ? "" : ", ") + itos(p_doc->warnings) + (p_doc->warnings > 1 ? " avertissements" : " avertissement");
	}
	return label;
}

} // namespace

// ---------------------------------------------------------------------------
// Documents
// ---------------------------------------------------------------------------
ScriptDocument *EditorNode::_find_script(const String &p_path) const {
	for (ScriptDocument *doc : script_docs) {
		if (doc->path == p_path) {
			return doc;
		}
	}
	return nullptr;
}

ScriptDocument *EditorNode::_current_script() const {
	return script_current >= 0 && script_current < (int)script_docs.size() ? script_docs[script_current] : nullptr;
}

// Recopie l'état du document courant dans les membres lus par le reste de l'éditeur.
void EditorNode::_sync_script_state() {
	script_dirty = false;
	for (const ScriptDocument *doc : script_docs) {
		script_dirty |= doc->dirty;
	}
	const ScriptDocument *doc = _current_script();
	script_path = doc ? doc->path : String();
	if (doc) {
		const TextEditor::DocPos cursor = doc->editor.GetMainCursorPosition();
		script_cursor_line = (int)cursor.line + 1;
		script_cursor_column = (int)cursor.index + 1;
	}
}

String EditorNode::_describe_dirty_scripts() const {
	std::vector<String> names;
	for (const ScriptDocument *doc : script_docs) {
		if (doc->dirty) {
			names.push_back("« " + path_get_file(doc->path) + " »");
		}
	}
	if (names.empty()) {
		return "Aucun script modifié.";
	}
	return names.size() == 1 ? "Le script " + names[0] + " a été modifié." : "Ces scripts ont été modifiés : " + str_join(names, ", ") + ".";
}

void EditorNode::_setup_script(ScriptDocument *p_doc) {
	CodeLanguages::register_all();
	p_doc->language = CodeLanguages::for_path(p_doc->path);
	p_doc->mexscript = path_get_extension(p_doc->path) == "mx";
	p_doc->pont_language = Pont::find_language(p_doc->path);
	p_doc->editor.SetLanguage(p_doc->language);
	p_doc->editor.SetTransactionCallback([p_doc](const std::vector<TextEditor::Change> &) {
		p_doc->dirty = true;
		p_doc->version++;
		p_doc->changed_at = ImGui::GetTime();
	});
	// Fenêtre de recherche en français.
	p_doc->editor.SetFindButtonLabel("Suivant");
	p_doc->editor.SetFindAllButtonLabel("Tout trouver");
	p_doc->editor.SetReplaceButtonLabel("Remplacer");
	p_doc->editor.SetReplaceAllButtonLabel("Tout remplacer");
	p_doc->editor.SetFindCapsButtonLabel("Aa");
	p_doc->editor.SetFindWholeWordButtonLabel("Mot");
	p_doc->editor.SetFindCloseButtonLabel("x");

	// Complétion : les propositions viennent de editor_code_tools.
	p_doc->autocomplete.triggerCharacters = p_doc->mexscript ? ".@" : ".";
	p_doc->autocomplete.noSuggestionsLabel = "Aucune proposition";
	p_doc->autocomplete.suggestionWidth = 62;
	p_doc->autocomplete.triggerDelay = std::chrono::milliseconds(120);
	p_doc->autocomplete.callback = [this, p_doc](TextEditor::AutoCompleteState &r_state) {
		r_state.suggestions.clear();
		r_state.labels.clear();
		const std::string text = p_doc->editor.GetText();
		std::vector<CodeTools::Completion> list;
		if (p_doc->mexscript) {
			const int line = (int)r_state.searchTermEnd.line;
			const int column = CodeTools::utf8_byte(p_doc->editor.GetLineText(line), (int)r_state.searchTermEnd.index);
			// Classe des nœuds désignés par $Chemin : lue dans la scène ouverte, depuis le
			// premier nœud qui porte ce script.
			CodeTools::set_node_type_resolver([this, p_doc](const std::string &p_node_path) -> String {
				Node *owner = find_script_owner(scene_root, p_doc->path);
				Node *node = owner ? owner->get_node_or_null(p_node_path) : nullptr;
				return node ? node->get_class() : String();
			});
			list = CodeTools::complete_mexscript(text, line, column, r_state.searchTerm);
		} else {
			list = CodeTools::complete_words(text, CodeLanguages::keywords_of(p_doc->language), r_state.searchTerm);
		}
		for (const CodeTools::Completion &item : list) {
			r_state.suggestions.push_back(item.insert);
			r_state.labels.push_back(item.label);
		}
	};

	// Clic droit.
	p_doc->editor.SetTextContextMenuCallback([this, p_doc](TextEditor::PopupData &r_data) {
		// Le menu s'ouvre depuis le widget de texte : on y remet la police et les espacements
		// de l'interface.
		ImGui::PushFont(font_ui, ImGui::GetStyle().FontSizeBase);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(script_item_spacing_x, script_item_spacing_y));
		const int line = (int)r_data.pos.line;
		int fix_count = 0;
		for (size_t i = 0; i < p_doc->diagnostics.size(); i++) {
			const Diagnostic &diagnostic = p_doc->diagnostics[i];
			if (diagnostic.line != line) {
				continue;
			}
			for (size_t j = 0; j < diagnostic.fixes.size(); j++) {
				fix_count++;
				if (ImGui::MenuItem((ICON_CHECK "  " + diagnostic.fixes[j].label + "##fix" + itos((int64_t)(i * 10 + j))).c_str())) {
					const CodeTools::Fix fix = diagnostic.fixes[j];
					_defer([this, p_doc, fix]() {
						if (_find_script(p_doc->path) == p_doc) {
							replace_text(p_doc, CodeTools::apply_fix(p_doc->editor.GetText(), fix));
							_check_script(p_doc);
						}
					});
				}
			}
		}
		if (fix_count > 0) {
			ImGui::Separator();
		}
		if (ImGui::MenuItem("Couper", "Ctrl+X")) {
			p_doc->editor.Cut();
		}
		if (ImGui::MenuItem("Copier", "Ctrl+C")) {
			p_doc->editor.Copy();
		}
		if (ImGui::MenuItem("Coller", "Ctrl+V")) {
			p_doc->editor.Paste();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Commenter / décommenter", "Ctrl+/", false, p_doc->language != nullptr)) {
			p_doc->editor.ToggleComments();
		}
		if (ImGui::MenuItem("Mettre en forme le document", "Maj+Alt+F")) {
			_defer([this, p_doc]() {
				if (_find_script(p_doc->path) == p_doc) {
					_format_script(p_doc);
				}
			});
		}
		const std::string word = p_doc->editor.GetWord(r_data.pos);
		if (p_doc->mexscript && ClassDB::class_exists(word)) {
			ImGui::Separator();
			if (ImGui::MenuItem(("Aide sur « " + word + " »").c_str(), "F1")) {
				_open_doc(word);
			}
		}
		ImGui::PopStyleVar();
		ImGui::PopFont();
	});
}

void EditorNode::_apply_code_settings(ScriptDocument *p_doc) {
	// Thème : celui choisi, ou accordé au thème de l'éditeur.
	const bool automatic = pref_code_theme.empty() || pref_code_theme == "Automatique" || !CodeTools::find_theme(pref_code_theme);
	CodeTools::Theme theme = *CodeTools::find_theme(automatic ? (palette.dark ? "MEX Nuit" : "MEX Clair") : pref_code_theme);
	if (automatic) {
		theme.background = to_rgb(palette.bg_dark);
		theme.current_line = mix(theme.background, theme.text, 0.06f);
	}
	const bool spaces = p_doc->language && (p_doc->language->name == "Python");
	const std::string signature = std::string(theme.name) + "|" + itos(theme.background) + "|" + itos(pref_code_minimap) + itos(pref_code_line_numbers) + itos(pref_code_word_wrap) + itos(pref_code_whitespace) + itos(pref_code_folding) + itos(pref_code_pairs) + itos(pref_code_autocomplete) + "|" + itos(pref_code_tab_size);
	if (signature == p_doc->settings) {
		return;
	}
	p_doc->settings = signature;
	TextEditor &editor = p_doc->editor;
	editor.SetPalette(make_palette(theme));
	editor.SetTabSize((size_t)std::clamp(pref_code_tab_size, 2, 8));
	editor.SetInsertSpacesOnTabs(spaces);
	editor.SetShowLineNumbersEnabled(pref_code_line_numbers);
	editor.SetShowMiniMapEnabled(pref_code_minimap);
	editor.SetShowScrollbarMiniMapEnabled(true);
	editor.SetWordWrapEnabled(pref_code_word_wrap);
	editor.SetShowWhitespacesEnabled(pref_code_whitespace);
	editor.SetShowMatchingBrackets(true);
	editor.SetLineFoldingEnabled(pref_code_folding);
	editor.SetCompletePairedGlyphs(pref_code_pairs);
	editor.SetAutoIndentEnabled(true);
	editor.SetShowCurrentLineHighlightEnabled(true);
	editor.SetLineSpacing(1.15f);
	editor.SetAutoCompleteConfig(pref_code_autocomplete ? &p_doc->autocomplete : nullptr);
}

void EditorNode::_open_script(const String &p_path) {
	if (p_path.empty()) {
		return;
	}
	ScriptDocument *doc = _find_script(p_path);
	if (doc) {
		// Déjà ouvert : rechargé si le fichier a changé sur le disque et qu'il n'y a rien à perdre.
		if (!doc->dirty && FileAccess::get_modified_time(p_path) != doc->mtime) {
			_reload_script_from_disk(p_path);
		}
	} else {
		Error err = OK;
		const String text = FileAccess::get_file_as_string(p_path, &err);
		if (err != OK) {
			print_error("Impossible d'ouvrir le fichier : " + p_path);
			return;
		}
		doc = new ScriptDocument;
		doc->id = next_document_id++;
		doc->path = p_path;
		doc->mtime = FileAccess::get_modified_time(p_path);
		_setup_script(doc);
		doc->editor.SetText(text);
		script_docs.push_back(doc);
	}
	for (int i = 0; i < (int)script_docs.size(); i++) {
		if (script_docs[i] == doc) {
			script_current = i;
			script_tab_request = i;
		}
	}
	doc->want_focus = true;
	focus_script = true;
	_sync_script_state();
}

// Relit depuis le disque les fichiers ouverts (un seul, ou tous si p_path est vide) : après une
// écriture par MEX Agent, par l'inspecteur ou par un autre programme.
void EditorNode::_reload_script_from_disk(const String &p_path) {
	for (ScriptDocument *doc : script_docs) {
		if (!p_path.empty() && doc->path != p_path) {
			continue;
		}
		Error err = OK;
		const String text = FileAccess::get_file_as_string(doc->path, &err);
		if (err != OK) {
			continue;
		}
		if (text != String(doc->editor.GetText())) {
			const TextEditor::DocPos cursor = doc->editor.GetMainCursorPosition();
			doc->editor.SetText(text);
			doc->editor.SetCursor(cursor);
		}
		doc->dirty = false;
		doc->mtime = FileAccess::get_modified_time(doc->path);
		doc->version++;
		doc->changed_at = 0.0;
	}
	_sync_script_state();
}

void EditorNode::_reload_script_resource(const String &p_path, const String &p_source) {
	script_error.clear();
	script_error_line = 0;
	const int pont_language = Pont::find_language(p_path);
	if (pont_language >= 0) {
		// Lua, JavaScript, Python, C# : l'outil installé charge le script (pour C#, il compile
		// tous les .cs du projet) et signale les erreurs. Le jeu en cours garde l'ancien code
		// jusqu'à son prochain lancement.
		Pont::Description description;
		Ref<PontScript> script = Ref<PontScript>(Object::cast_to<PontScript>(ResourceCache::get(p_path).ptr()));
		if (script.is_valid()) {
			script->set_source_code(p_source);
			script->reload();
			description = script->get_description();
		} else {
			Pont::describe((Pont::Language)pont_language, p_path, p_source, description);
			if (description.not_a_script) {
				return; // un module employé par d'autres scripts : rien à signaler
			}
			if (!description.valid) {
				print_error("Script : " + (description.error.find(p_path) == String::npos ? p_path + " - " : String()) + description.error);
			}
		}
		if (!description.valid) {
			script_error = description.error;
			script_error_line = description.error_line;
		}
		return;
	}
	if (path_get_extension(p_path) != "mx") {
		return;
	}
	// Si le script est déjà chargé (nœuds de la scène, jeu en cours), on le recompile sur place :
	// les variables exportées de l'inspecteur et le jeu lancé suivent la modification.
	Ref<MexScript> script = Ref<MexScript>(Object::cast_to<MexScript>(ResourceCache::get(p_path).ptr()));
	if (script.is_valid()) {
		script->set_source_code(p_source);
		if (script->reload() != OK) {
			script_error = script->get_error_message();
			script_error_line = script->get_error_line();
		}
		return;
	}
	MXParseResult result;
	MexScriptParser::parse(p_source, result);
	if (!result.has_error && !ClassDB::class_exists(result.extends)) {
		result.has_error = true;
		result.error = "Classe de base inconnue : '" + result.extends + "'.";
		result.error_line = 1;
	}
	if (result.has_error) {
		script_error = result.error;
		script_error_line = result.error_line;
		print_error(vformat("Script : %s:%d - %s", p_path.c_str(), result.error_line, result.error.c_str()));
	}
}

void EditorNode::_save_script_document(ScriptDocument *p_doc) {
	if (!p_doc) {
		return;
	}
	const std::string original = p_doc->editor.GetText();
	std::string text = original;
	int fixes = 0;
	if (p_doc->mexscript) {
		if (pref_code_fix_on_save) {
			text = CodeTools::apply_safe_fixes(text, &fixes);
		}
		if (pref_code_format_on_save) {
			const CodeTools::FormatResult formatted = CodeTools::format_mexscript(text);
			if (formatted.ok) {
				text = formatted.text;
			}
		} else if (pref_code_tidy_on_save) {
			text = CodeTools::tidy_text(text);
		}
	} else if (pref_code_tidy_on_save && path_get_extension(p_doc->path) != "md") {
		// Markdown : deux espaces en fin de ligne ont un sens, on n'y touche pas.
		text = CodeTools::tidy_text(text);
	}
	if (text != original) {
		replace_text(p_doc, text);
	}
	if (FileAccess::write_string(p_doc->path, text) != OK) {
		print_error("Impossible d'enregistrer : " + p_doc->path);
		return;
	}
	p_doc->dirty = false;
	p_doc->mtime = FileAccess::get_modified_time(p_doc->path);
	_reload_script_resource(p_doc->path, text);
	p_doc->saved_error = p_doc->pont_language >= 0 ? script_error : String();
	p_doc->saved_error_line = script_error_line;
	_check_script(p_doc);
	if (script_error.empty()) {
		print_line("Script enregistré : " + p_doc->path + (fixes > 0 ? " (" + itos(fixes) + (fixes > 1 ? " corrections automatiques)" : " correction automatique)") : String()));
	}
	_sync_script_state();
}

// Enregistre tous les fichiers modifiés (avant de lancer le jeu, d'exporter, de quitter...).
void EditorNode::_save_script() {
	for (ScriptDocument *doc : script_docs) {
		if (doc->dirty) {
			_save_script_document(doc);
		}
	}
	_sync_script_state();
}

void EditorNode::_close_script(int p_index, bool p_force) {
	if (p_index < 0 || p_index >= (int)script_docs.size()) {
		return;
	}
	ScriptDocument *doc = script_docs[p_index];
	if (doc->dirty && !p_force) {
		const String path = doc->path;
		auto close = [this, path](bool p_save) {
			for (int i = 0; i < (int)script_docs.size(); i++) {
				if (script_docs[i]->path == path) {
					if (p_save) {
						_save_script_document(script_docs[i]);
					}
					_close_script(i, true);
					break;
				}
			}
		};
		_confirm("Script non enregistré", "Enregistrer les modifications de « " + path + " » ?", {
																										 { "Enregistrer", [close]() { close(true); } },
																										 { "Ne pas enregistrer", [close]() { close(false); } },
																										 { "Annuler", nullptr },
																								 });
		return;
	}
	delete doc;
	script_docs.erase(script_docs.begin() + p_index);
	if (script_current >= (int)script_docs.size()) {
		script_current = (int)script_docs.size() - 1;
	} else if (p_index < script_current) {
		script_current--;
	}
	script_tab_request = script_current;
	if (ScriptDocument *current = _current_script()) {
		current->want_focus = true;
	}
	_sync_script_state();
}

void EditorNode::_close_all_scripts() {
	for (ScriptDocument *doc : script_docs) {
		delete doc;
	}
	script_docs.clear();
	script_current = -1;
	script_tab_request = -1;
	script_error.clear();
	script_error_line = 0;
	_sync_script_state();
}

void EditorNode::_check_external_changes() {
	for (int i = (int)script_docs.size() - 1; i >= 0; i--) {
		ScriptDocument *doc = script_docs[i];
		if (!FileAccess::exists(doc->path)) {
			if (!doc->dirty) {
				_close_script(i, true);
			}
			continue;
		}
		const uint64_t mtime = FileAccess::get_modified_time(doc->path);
		if (mtime == doc->mtime) {
			continue;
		}
		if (doc->dirty) {
			doc->mtime = mtime;
			print_warning("Le fichier « " + doc->path + " » a été modifié en dehors de l'éditeur ; la version de l'éditeur est conservée.");
			continue;
		}
		_reload_script_from_disk(doc->path);
		_reload_script_resource(doc->path, doc->editor.GetText());
		print_line("Script rechargé depuis le disque : " + doc->path);
	}
}

// ---------------------------------------------------------------------------
// Vérification, corrections, mise en forme
// ---------------------------------------------------------------------------
void EditorNode::_check_script(ScriptDocument *p_doc) {
	p_doc->checked_version = p_doc->version;
	p_doc->diagnostics.clear();
	p_doc->errors = p_doc->warnings = 0;
	p_doc->editor.ClearMarkers();
	p_doc->editor.ClearSquiggles();
	const std::string text = p_doc->editor.GetText();
	if (p_doc->mexscript) {
		p_doc->diagnostics = CodeTools::check_mexscript(text);
	} else if (p_doc->pont_language >= 0) {
		// L'erreur vient de l'outil du langage, au dernier enregistrement : elle reste affichée
		// jusqu'au suivant.
		if (!p_doc->saved_error.empty()) {
			Diagnostic diagnostic;
			diagnostic.line = std::max(0, p_doc->saved_error_line - 1);
			diagnostic.message = String(Pont::get_language_info((Pont::Language)p_doc->pont_language).name) + " : " + p_doc->saved_error;
			p_doc->diagnostics.push_back(diagnostic);
		}
	} else if (path_get_extension(p_doc->path) == "json" && !str_strip(text).empty()) {
		Variant value;
		String error;
		if (!JSON::parse(text, value, &error)) {
			Diagnostic diagnostic;
			// Le message donne la position : « ligne N ».
			const size_t at = error.find("ligne ");
			diagnostic.line = at == std::string::npos ? 0 : std::max(0, atoi(error.c_str() + at + 6) - 1);
			diagnostic.message = "JSON : " + error;
			p_doc->diagnostics.push_back(diagnostic);
		}
	}
	const int line_count = (int)p_doc->editor.GetLineCount();
	for (Diagnostic &diagnostic : p_doc->diagnostics) {
		diagnostic.line = std::clamp(diagnostic.line, 0, std::max(0, line_count - 1));
		const bool error = diagnostic.severity == Diagnostic::SEVERITY_ERROR;
		const bool warning = diagnostic.severity == Diagnostic::SEVERITY_WARNING;
		p_doc->errors += error ? 1 : 0;
		p_doc->warnings += warning ? 1 : 0;
		const Color color = error ? palette.error : warning ? palette.warning : palette.info;
		const std::string line = p_doc->editor.GetLineText(diagnostic.line);
		int start = 0, end = 0;
		if (diagnostic.column_end > diagnostic.column_start) {
			start = CodeTools::utf8_index(line, diagnostic.column_start);
			end = CodeTools::utf8_index(line, diagnostic.column_end);
		} else {
			size_t first = 0;
			while (first < line.size() && (line[first] == ' ' || line[first] == '\t')) {
				first++;
			}
			start = CodeTools::utf8_index(line, (int)first);
			end = CodeTools::utf8_index(line, (int)line.size());
		}
		if (end > start) {
			p_doc->editor.AddSquiggle(TextEditor::DocPos(diagnostic.line, start), TextEditor::DocPos(diagnostic.line, end), (size_t)diagnostic.severity, EditorUI::u32(color));
		}
		p_doc->editor.AddMarker(diagnostic.line, EditorUI::u32(color, 0.28f), 0, "", "");
	}
}

void EditorNode::_format_script(ScriptDocument *p_doc) {
	if (!p_doc) {
		return;
	}
	const std::string text = p_doc->editor.GetText();
	std::string formatted;
	if (p_doc->mexscript) {
		const CodeTools::FormatResult result = CodeTools::format_mexscript(text);
		if (!result.ok) {
			print_warning(result.message);
			return;
		}
		formatted = result.text;
	} else if (path_get_extension(p_doc->path) == "json") {
		Variant value;
		String error;
		if (!JSON::parse(text, value, &error)) {
			print_warning("Mise en forme impossible : le JSON contient une erreur (" + error + ").");
			return;
		}
		formatted = JSON::stringify(value, "\t") + "\n";
	} else {
		formatted = CodeTools::tidy_text(text);
	}
	if (formatted == text) {
		print_line("Mise en forme : rien à changer dans " + path_get_file(p_doc->path) + ".");
		return;
	}
	replace_text(p_doc, formatted);
	_check_script(p_doc);
	print_line("Document mis en forme : " + path_get_file(p_doc->path) + ".");
}

// Applique les corrections proposées ; p_all : toutes, sinon seulement celles sans risque.
void EditorNode::_fix_script(ScriptDocument *p_doc, bool p_all) {
	if (!p_doc || !p_doc->mexscript) {
		return;
	}
	int count = 0;
	const std::string text = p_doc->editor.GetText();
	const std::string fixed = p_all ? CodeTools::apply_all_fixes(text, &count) : CodeTools::apply_safe_fixes(text, &count);
	if (fixed != text) {
		replace_text(p_doc, fixed);
	}
	_check_script(p_doc);
	print_line(count == 0 ? String("Aucune correction à appliquer.") : itos(count) + (count > 1 ? " corrections appliquées (Ctrl+Z pour annuler)." : " correction appliquée (Ctrl+Z pour annuler)."));
}

void EditorNode::_set_code_theme(const String &p_name) {
	pref_code_theme = p_name;
	_save_prefs();
}

// Commandes des scénarios de test : « script <action> [argument] ».
void EditorNode::_script_test_command(const String &p_action, const String &p_argument) {
	ScriptDocument *doc = _current_script();
	if (p_action == "ouvrir") {
		_open_script(p_argument);
	} else if (p_action == "theme") {
		pref_code_theme = p_argument;
	} else if (p_action == "minimap") {
		pref_code_minimap = p_argument != "0";
	} else if (p_action == "langages") {
		languages_open = true; // fenêtre « Langages de script »
	} else if (p_action == "attacher") {
		// Attache (et crée au besoin) un script au nœud choisi, sinon à la racine, puis
		// enregistre la scène.
		_attach_script(_get_selected() ? _get_selected() : scene_root, p_argument);
		_save_scene_or_ask();
	} else if (p_action == "jouer") {
		_defer([this]() { _play_main(); });
	} else if (p_action == "arreter") {
		_defer([this]() { _stop(); });
	} else if (!doc) {
		return;
	} else if (p_action == "former") {
		_format_script(doc);
	} else if (p_action == "corriger") {
		_fix_script(doc, p_argument == "tout");
	} else if (p_action == "enregistrer") {
		_save_script_document(doc);
	} else if (p_action == "fermer") {
		_close_script(script_current, true);
	} else if (p_action == "ligne") {
		doc->editor.SetCursor(TextEditor::DocPos((size_t)std::max(0, atoi(p_argument.c_str()) - 1), 0));
		doc->want_focus = true;
	} else if (p_action == "fin") {
		// Curseur à la fin de la ligne donnée, pour y taper du texte.
		const size_t line = (size_t)std::max(0, atoi(p_argument.c_str()) - 1);
		doc->editor.SetCursor(TextEditor::DocPos(line, (size_t)CodeTools::utf8_index(doc->editor.GetLineText(line), 1 << 20)));
		doc->want_focus = true;
	} else if (p_action == "curseur") {
		const TextEditor::DocPos cursor = doc->editor.GetMainCursorPosition();
		print_line("CURSEUR " + itos((int64_t)cursor.line + 1) + " " + itos((int64_t)cursor.index + 1) + (doc->dirty ? " modifié" : " intact"));
	} else if (p_action == "texte") {
		print_line("TEXTE DU SCRIPT\n" + String(doc->editor.GetText()) + "FIN DU TEXTE");
	} else if (p_action == "problemes") {
		_check_script(doc);
		for (const Diagnostic &diagnostic : doc->diagnostics) {
			print_line("PROBLEME " + itos(diagnostic.line + 1) + " : " + diagnostic.message);
		}
		print_line("PROBLEMES " + itos((int64_t)doc->diagnostics.size()));
	}
}

// ---------------------------------------------------------------------------
// Interface
// ---------------------------------------------------------------------------
void EditorNode::_draw_script_menu(ScriptDocument *p_doc) {
	if (!ImGui::BeginMenuBar()) {
		return;
	}
	bool prefs_changed = false;
	if (ImGui::BeginMenu("Fichier")) {
		if (ImGui::MenuItem("Enregistrer", "Ctrl+S", false, p_doc != nullptr)) {
			_save_script_document(p_doc);
		}
		if (ImGui::MenuItem("Tout enregistrer", nullptr, false, script_dirty)) {
			_save_script();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Fermer", "Ctrl+W", false, p_doc != nullptr)) {
			const int index = script_current;
			_defer([this, index]() { _close_script(index); });
		}
		if (ImGui::MenuItem("Fermer les autres", nullptr, false, script_docs.size() > 1)) {
			const String keep = p_doc ? p_doc->path : String();
			_defer([this, keep]() {
				for (int i = (int)script_docs.size() - 1; i >= 0; i--) {
					if (script_docs[i]->path != keep && !script_docs[i]->dirty) {
						_close_script(i, true);
					}
				}
			});
		}
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Édition", p_doc != nullptr)) {
		TextEditor &editor = p_doc->editor;
		if (ImGui::MenuItem("Annuler", "Ctrl+Z", false, editor.CanUndo())) {
			editor.Undo();
		}
		if (ImGui::MenuItem("Rétablir", "Ctrl+Y", false, editor.CanRedo())) {
			editor.Redo();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Couper", "Ctrl+X")) {
			editor.Cut();
		}
		if (ImGui::MenuItem("Copier", "Ctrl+C")) {
			editor.Copy();
		}
		if (ImGui::MenuItem("Coller", "Ctrl+V")) {
			editor.Paste();
		}
		if (ImGui::MenuItem("Tout sélectionner", "Ctrl+A")) {
			editor.SelectAll();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Rechercher et remplacer...", "Ctrl+F")) {
			editor.OpenFindReplaceWindow();
		}
		if (ImGui::MenuItem("Occurrence suivante", "Ctrl+G", false, editor.HasFindString())) {
			editor.FindNext();
		}
		if (ImGui::MenuItem("Sélectionner l'occurrence suivante du mot", "Ctrl+D")) {
			editor.AddNextOccurrence();
		}
		if (ImGui::MenuItem("Aller à la ligne...", "Ctrl+Maj+G")) {
			script_goto_open = true;
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Commenter / décommenter", "Ctrl+/", false, p_doc->language != nullptr)) {
			editor.ToggleComments();
		}
		if (ImGui::MenuItem("Indenter", "Tab")) {
			editor.IndentLines();
		}
		if (ImGui::MenuItem("Désindenter", "Maj+Tab")) {
			editor.DeindentLines();
		}
		if (ImGui::MenuItem("Monter la ligne", "Alt+Haut")) {
			editor.MoveUpLines();
		}
		if (ImGui::MenuItem("Descendre la ligne", "Alt+Bas")) {
			editor.MoveDownLines();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Sélection en MAJUSCULES")) {
			editor.SelectionToUpperCase();
		}
		if (ImGui::MenuItem("Sélection en minuscules")) {
			editor.SelectionToLowerCase();
		}
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Mise en forme", p_doc != nullptr)) {
		if (ImGui::MenuItem("Mettre en forme le document", "Maj+Alt+F")) {
			_format_script(p_doc);
		}
		ImGui::SetItemTooltip("MexScript : indentation, espaces autour des opérateurs et après les virgules,\ncommentaires, lignes vides. JSON : réécrit avec une indentation régulière.\nAutres fichiers : espaces de fin de ligne retirés.");
		if (ImGui::MenuItem("Appliquer les corrections sûres", nullptr, false, p_doc->mexscript)) {
			_fix_script(p_doc, false);
		}
		if (ImGui::MenuItem("Appliquer toutes les corrections proposées", nullptr, false, p_doc->mexscript)) {
			_fix_script(p_doc, true);
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Retirer les espaces de fin de ligne")) {
			p_doc->editor.StripTrailingWhitespaces();
		}
		if (ImGui::MenuItem("Indentation : espaces vers tabulations")) {
			p_doc->editor.SpacesToTabs();
		}
		if (ImGui::MenuItem("Indentation : tabulations vers espaces", nullptr, false, !p_doc->mexscript)) {
			p_doc->editor.TabsToSpaces();
		}
		ImGui::Separator();
		ImGui::TextDisabled("À l'enregistrement");
		prefs_changed |= ImGui::MenuItem("Nettoyer les fins de ligne", nullptr, &pref_code_tidy_on_save);
		prefs_changed |= ImGui::MenuItem("Appliquer les corrections sûres##save", nullptr, &pref_code_fix_on_save);
		prefs_changed |= ImGui::MenuItem("Mettre en forme le document##save", nullptr, &pref_code_format_on_save);
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Affichage")) {
		if (ImGui::BeginMenu(ICON_PALETTE "  Thème de couleurs")) {
			const bool automatic = pref_code_theme.empty() || pref_code_theme == "Automatique";
			if (ImGui::MenuItem("Automatique (suit le thème de l'éditeur)", nullptr, automatic)) {
				pref_code_theme = "Automatique";
				prefs_changed = true;
			}
			ImGui::Separator();
			for (const CodeTools::Theme &theme : CodeTools::get_themes()) {
				// Pastilles : fond, mot-clé, chaîne, nom connu.
				const ImVec2 pos = ImGui::GetCursorScreenPos();
				const float size = ImGui::GetTextLineHeight();
				ImDrawList *draw = ImGui::GetWindowDrawList();
				if (ImGui::MenuItem((String("            ") + theme.name).c_str(), theme.dark ? "sombre" : "clair", pref_code_theme == theme.name)) {
					pref_code_theme = theme.name;
					prefs_changed = true;
				}
				const uint32_t swatches[] = { theme.background, theme.keyword, theme.string, theme.identifier };
				for (int i = 0; i < 4; i++) {
					const ImVec2 a(pos.x + ES(4) + i * (size * 0.62f), pos.y + size * 0.12f);
					draw->AddRectFilled(a, ImVec2(a.x + size * 0.55f, a.y + size * 0.8f), rgb(swatches[i]), 2.0f);
					draw->AddRect(a, ImVec2(a.x + size * 0.55f, a.y + size * 0.8f), EditorUI::u32(palette.border), 2.0f);
				}
			}
			ImGui::EndMenu();
		}
		ImGui::Separator();
		prefs_changed |= ImGui::MenuItem("Numéros de ligne", nullptr, &pref_code_line_numbers);
		prefs_changed |= ImGui::MenuItem("Mini-carte", nullptr, &pref_code_minimap);
		prefs_changed |= ImGui::MenuItem("Retour à la ligne automatique", nullptr, &pref_code_word_wrap);
		prefs_changed |= ImGui::MenuItem("Espaces et tabulations visibles", nullptr, &pref_code_whitespace);
		prefs_changed |= ImGui::MenuItem("Pliage des blocs", nullptr, &pref_code_folding);
		prefs_changed |= ImGui::MenuItem("Liste des problèmes", nullptr, &pref_code_problems);
		ImGui::Separator();
		prefs_changed |= ImGui::MenuItem("Complétion automatique", "Ctrl+Espace", &pref_code_autocomplete);
		prefs_changed |= ImGui::MenuItem("Fermer les parenthèses et les guillemets", nullptr, &pref_code_pairs);
		ImGui::Separator();
		if (ImGui::MenuItem("Agrandir le texte", "Ctrl +")) {
			_zoom_code(1.0f);
		}
		if (ImGui::MenuItem("Réduire le texte", "Ctrl -")) {
			_zoom_code(-1.0f);
		}
		if (ImGui::MenuItem("Taille du texte de l'interface", "Ctrl+0")) {
			pref_code_font_size = 0.0f;
			prefs_changed = true;
		}
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Aide")) {
		if (ImGui::MenuItem("Guide de MexScript")) {
			_open_doc_page("docs/mexscript.md");
		}
		if (ImGui::MenuItem("Lua, JavaScript, Python et C#")) {
			_open_doc_page("docs/langages.md");
		}
		if (ImGui::MenuItem("Langages de script...")) {
			languages_open = true;
		}
		if (ImGui::MenuItem("Référence des classes", "F1")) {
			_open_doc(p_doc && ClassDB::class_exists(p_doc->editor.GetWord(p_doc->editor.GetMainCursorPosition())) ? String(p_doc->editor.GetWord(p_doc->editor.GetMainCursorPosition())) : String("Node"));
		}
		ImGui::Separator();
		ImGui::TextDisabled("Raccourcis utiles");
		ImGui::TextDisabled("Ctrl+Espace : propositions       Ctrl+. : corriger");
		ImGui::TextDisabled("Ctrl+D : mot suivant             Ctrl+clic : curseur de plus");
		ImGui::TextDisabled("Alt+Haut / Bas : déplacer la ligne   Ctrl+/ : commenter");
		ImGui::TextDisabled("Ctrl+molette : taille du texte   Maj+Alt+F : mettre en forme");
		ImGui::EndMenu();
	}
	ImGui::EndMenuBar();
	if (prefs_changed) {
		_save_prefs();
	}
}

void EditorNode::_zoom_code(float p_delta) {
	const float current = pref_code_font_size > 0.0f ? pref_code_font_size : pref_font_size;
	pref_code_font_size = std::clamp(current + p_delta, 10.0f, 32.0f);
	_save_prefs();
}

void EditorNode::_draw_script_dock() {
	ScriptDocument *focus_doc = nullptr;
	if (focus_script) {
		focus_script = false;
		ImGui::SetNextWindowFocus();
		focus_doc = _current_script();
	}
	_sync_script_state();
	const bool visible = ImGui::Begin(ICON_DOCK_SCRIPT "  Script###Script", nullptr, ImGuiWindowFlags_MenuBar | (script_dirty ? ImGuiWindowFlags_UnsavedDocument : 0));
	if (!visible) {
		ImGui::End();
		return;
	}
	workspace_active = WORKSPACE_SCRIPT;
	_draw_script_menu(_current_script());

	if (script_docs.empty()) {
		ImGui::Spacing();
		ImGui::TextDisabled("Aucun fichier ouvert.");
		ImGui::TextWrapped("Double-cliquez sur un script dans le dock « Fichiers », ou faites un clic droit sur un nœud puis « Attacher un script ».");
		ImGui::Spacing();
		ImGui::TextWrapped("L'éditeur colore MexScript (.mx), Lua, JavaScript, Python, C#, JSON, Markdown et les shaders ; il complète le code, signale les erreurs pendant la saisie et propose leurs corrections.");
		ImGui::End();
		return;
	}

	// --- Onglets ---
	int close_index = -1;
	if (ImGui::BeginTabBar("##scripts", ImGuiTabBarFlags_Reorderable | ImGuiTabBarFlags_FittingPolicyScroll | ImGuiTabBarFlags_TabListPopupButton)) {
		for (int i = 0; i < (int)script_docs.size(); i++) {
			ScriptDocument *doc = script_docs[i];
			bool open = true;
			ImGuiTabItemFlags flags = doc->dirty ? ImGuiTabItemFlags_UnsavedDocument : 0;
			if (script_tab_request == i) {
				flags |= ImGuiTabItemFlags_SetSelected;
			}
			const String label = path_get_file(doc->path) + "###doc" + itos(doc->id);
			if (doc->errors > 0) {
				ImGui::PushStyleColor(ImGuiCol_Text, EditorUI::col(palette.error));
			}
			const bool selected = ImGui::BeginTabItem(label.c_str(), &open, flags);
			if (doc->errors > 0) {
				ImGui::PopStyleColor();
			}
			ImGui::SetItemTooltip("%s", doc->path.c_str());
			if (ImGui::IsItemClicked(ImGuiMouseButton_Middle)) {
				open = false;
			}
			if (selected) {
				if (script_tab_request < 0 && script_current != i) {
					script_current = i;
					doc->want_focus = true;
				}
				ImGui::EndTabItem();
			}
			if (!open) {
				close_index = i;
			}
		}
		ImGui::EndTabBar();
	}
	script_tab_request = -1;
	ScriptDocument *doc = _current_script();
	if (!doc) {
		script_current = 0;
		doc = script_docs[0];
	}
	if (focus_doc == doc) {
		doc->want_focus = true;
	}
	_apply_code_settings(doc);

	// Vérification après une courte pause dans la saisie.
	if (doc->checked_version != doc->version && ImGui::GetTime() - doc->changed_at > 0.35) {
		_check_script(doc);
	}

	const bool window_focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
	ImGuiIO &io = ImGui::GetIO();
	if (ImGui::IsWindowFocused()) {
		doc->want_focus = true; // la fenêtre a le focus, mais aucun de ses champs : on le rend au texte
	}
	// --- Raccourcis de l'éditeur de code (pas pendant qu'un menu ou une petite fenêtre est ouvert) ---
	const bool popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
	if (window_focused && !popup_open) {
		if (ImGui::IsKeyChordPressed(ImGuiMod_Shift | ImGuiMod_Alt | ImGuiKey_F)) {
			_format_script(doc);
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_W)) {
			close_index = script_current;
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_G)) {
			script_goto_open = true;
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Period)) {
			script_quickfix_open = true;
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Equal) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadAdd)) {
			_zoom_code(1.0f);
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Minus) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadSubtract)) {
			_zoom_code(-1.0f);
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_0)) {
			pref_code_font_size = 0.0f;
			_save_prefs();
		}
	}
	script_has_focus = window_focused;
	script_help_word.clear();
	if (window_focused && doc->mexscript) {
		const std::string word = doc->editor.GetWord(doc->editor.GetMainCursorPosition());
		if (ClassDB::class_exists(word)) {
			script_help_word = word; // F1 ouvre l'aide de cette classe
		}
	}
	// Ctrl + molette au-dessus du texte : taille du texte.
	if (io.KeyCtrl && io.MouseWheel != 0.0f && ImGui::IsMouseHoveringRect(doc->rect_min, doc->rect_max) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) {
		_zoom_code(io.MouseWheel > 0.0f ? 1.0f : -1.0f);
		io.MouseWheel = 0.0f;
	}

	// --- Hauteurs : texte, liste des problèmes, barre d'état ---
	const float status_height = ImGui::GetFrameHeightWithSpacing();
	const bool show_problems = pref_code_problems && !doc->diagnostics.empty();
	const int problem_rows = std::min<int>((int)doc->diagnostics.size(), 3);
	const float problems_height = show_problems ? problem_rows * ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2 : 0.0f;

	script_item_spacing_x = ImGui::GetStyle().ItemSpacing.x;
	script_item_spacing_y = ImGui::GetStyle().ItemSpacing.y;
	if (font_mono) {
		ImGui::PushFont(font_mono, pref_code_font_size > 0.0f ? ES(pref_code_font_size) : 0.0f);
	}
	if (doc->want_focus && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
		doc->want_focus = false;
		doc->editor.SetFocus();
	}
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const ImVec2 available = ImGui::GetContentRegionAvail();
	const float editor_height = std::max(ES(60), available.y - status_height - problems_height);
	doc->editor.Render(("##code" + itos(doc->id)).c_str(), ImVec2(available.x, editor_height));
	doc->rect_min = origin;
	doc->rect_max = ImVec2(origin.x + available.x, origin.y + editor_height);
	if (font_mono) {
		ImGui::PopFont();
	}

	// --- Survol : après une courte pause, le problème de la ligne puis l'aide sur le mot ---
	{
		const bool over = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && doc->editor.IsMousePosOverGlyph(io.MousePos) && !ImGui::IsAnyMouseDown() && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
		if (!over || io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f || io.MouseWheel != 0.0f || !io.InputQueueCharacters.empty()) {
			script_hover_time = over && script_hover_time > 0.45f && io.MouseDelta.x == 0.0f && io.MouseDelta.y == 0.0f ? script_hover_time : 0.0f;
			if (!over) {
				script_hover_time = 0.0f;
			}
		} else {
			script_hover_time += io.DeltaTime;
		}
		if (over && script_hover_time > 0.45f) {
			const TextEditor::DocPos pos = doc->editor.GetDocPosAtMousePos(io.MousePos);
			const std::string line_text = doc->editor.GetLineText(pos.line);
			const int byte = CodeTools::utf8_byte(line_text, (int)pos.index);
			std::vector<const Diagnostic *> found;
			for (const Diagnostic &diagnostic : doc->diagnostics) {
				const bool whole_line = diagnostic.column_end <= diagnostic.column_start;
				if (diagnostic.line == (int)pos.line && (whole_line || (byte >= diagnostic.column_start && byte <= diagnostic.column_end))) {
					found.push_back(&diagnostic);
				}
			}
			const String help = doc->mexscript ? CodeTools::describe_symbol(doc->editor.GetText(), doc->editor.GetWordAtMousePos(io.MousePos)) : String();
			if (!found.empty() || !help.empty()) {
				ImGui::BeginTooltip();
				ImGui::PushTextWrapPos(ES(460));
				for (const Diagnostic *diagnostic : found) {
					const Color color = diagnostic->severity == Diagnostic::SEVERITY_ERROR ? palette.error : diagnostic->severity == Diagnostic::SEVERITY_WARNING ? palette.warning : palette.info;
					ImGui::TextColored(EditorUI::col(color), "%s", diagnostic->message.c_str());
					if (!diagnostic->fixes.empty()) {
						ImGui::TextDisabled("Ctrl+. ou clic droit : %s", diagnostic->fixes[0].label.c_str());
					}
				}
				if (!found.empty() && !help.empty()) {
					ImGui::Separator();
				}
				if (!help.empty()) {
					ImGui::TextUnformatted(help.c_str());
				}
				ImGui::PopTextWrapPos();
				ImGui::EndTooltip();
			}
		}
	}

	// --- Correction rapide (Ctrl+.) : corrections du problème de la ligne du curseur ---
	const TextEditor::DocPos cursor = doc->editor.GetMainCursorPosition();
	if (script_quickfix_open) {
		script_quickfix_open = false;
		ImGui::SetNextWindowPos(doc->editor.DocPos2ScreenPos(TextEditor::DocPos(cursor.line + 1, cursor.index)));
		ImGui::OpenPopup("##quickfix");
	}
	if (ImGui::BeginPopup("##quickfix")) {
		int offered = 0;
		// Entrée applique la première correction proposée.
		const bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
		for (size_t i = 0; i < doc->diagnostics.size(); i++) {
			const Diagnostic &diagnostic = doc->diagnostics[i];
			if (diagnostic.line != (int)cursor.line) {
				continue;
			}
			ImGui::TextDisabled("%s", diagnostic.message.c_str());
			for (size_t j = 0; j < diagnostic.fixes.size(); j++) {
				if (ImGui::Selectable((ICON_CHECK "  " + diagnostic.fixes[j].label + "##q" + itos((int64_t)(i * 10 + j))).c_str(), offered == 0) || (enter && offered == 0)) {
					replace_text(doc, CodeTools::apply_fix(doc->editor.GetText(), diagnostic.fixes[j]));
					doc->changed_at = 0.0;
					doc->want_focus = true;
					ImGui::CloseCurrentPopup();
				}
				offered++;
			}
		}
		if (offered == 0) {
			ImGui::TextDisabled("Aucune correction proposée pour cette ligne.");
		}
		ImGui::EndPopup();
	}

	// --- Aller à la ligne ---
	if (script_goto_open) {
		script_goto_open = false;
		script_goto_line = (int)cursor.line + 1;
		ImGui::SetNextWindowPos(ImVec2((doc->rect_min.x + doc->rect_max.x) * 0.5f, doc->rect_min.y + ES(8)), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
		ImGui::OpenPopup("Aller à la ligne##goto");
	}
	if (ImGui::BeginPopup("Aller à la ligne##goto")) {
		if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
			doc->want_focus = true;
			ImGui::CloseCurrentPopup();
		}
		ImGui::Text("Aller à la ligne (1 à %d)", (int)doc->editor.GetLineCount());
		ImGui::SetNextItemWidth(ES(140));
		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}
		const bool entered = ImGui::InputInt("##line", &script_goto_line, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::SameLine();
		if (entered || ImGui::Button("Aller")) {
			const int line = std::clamp(script_goto_line, 1, (int)doc->editor.GetLineCount());
			doc->editor.SetCursor(TextEditor::DocPos((size_t)(line - 1), 0));
			doc->want_focus = true;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	// --- Liste des problèmes ---
	if (show_problems) {
		ImGui::BeginChild("##problems", ImVec2(0, problems_height - ImGui::GetStyle().ItemSpacing.y), ImGuiChildFlags_Borders);
		for (size_t i = 0; i < doc->diagnostics.size(); i++) {
			const Diagnostic &diagnostic = doc->diagnostics[i];
			const bool error = diagnostic.severity == Diagnostic::SEVERITY_ERROR;
			const bool warning = diagnostic.severity == Diagnostic::SEVERITY_WARNING;
			ImGui::PushID((int)i);
			ImGui::AlignTextToFramePadding();
			ImGui::TextColored(EditorUI::col(error ? palette.error : warning ? palette.warning : palette.info), "%s", error ? ICON_ERROR : warning ? ICON_WARNING : ICON_INFO);
			ImGui::SameLine();
			const String text = "Ligne " + itos(diagnostic.line + 1) + " : " + diagnostic.message;
			const float button_width = diagnostic.fixes.empty() ? 0.0f : ES(92);
			if (ImGui::Selectable(text.c_str(), false, ImGuiSelectableFlags_AllowOverlap, ImVec2(ImGui::GetContentRegionAvail().x - button_width, 0))) {
				doc->editor.SetCursor(TextEditor::DocPos((size_t)diagnostic.line, (size_t)CodeTools::utf8_index(doc->editor.GetLineText(diagnostic.line), diagnostic.column_start)));
				doc->want_focus = true;
			}
			ImGui::SetItemTooltip("%s", text.c_str());
			if (!diagnostic.fixes.empty()) {
				ImGui::SameLine();
				if (ImGui::SmallButton(ICON_CHECK " Corriger")) {
					const CodeTools::Fix fix = diagnostic.fixes[0];
					_defer([this, doc, fix]() {
						if (std::find(script_docs.begin(), script_docs.end(), doc) != script_docs.end()) {
							replace_text(doc, CodeTools::apply_fix(doc->editor.GetText(), fix));
							_check_script(doc);
						}
					});
				}
				ImGui::SetItemTooltip("%s", diagnostic.fixes[0].label.c_str());
			}
			ImGui::PopID();
		}
		ImGui::EndChild();
	}

	// --- Barre d'état ---
	ImGui::AlignTextToFramePadding();
	const Color state_color = doc->errors ? palette.error : doc->warnings ? palette.warning : palette.success;
	ImGui::TextColored(EditorUI::col(state_color), "%s", doc->errors ? ICON_ERROR : doc->warnings ? ICON_WARNING : ICON_CHECK);
	ImGui::SameLine();
	ImGui::TextUnformatted(severity_label(doc).c_str());
	if (doc->mexscript && !doc->diagnostics.empty()) {
		int fixable = 0;
		for (const Diagnostic &diagnostic : doc->diagnostics) {
			fixable += diagnostic.fixes.empty() ? 0 : 1;
		}
		if (fixable > 0) {
			ImGui::SameLine();
			if (ImGui::SmallButton((ICON_CHECK " Tout corriger (" + itos(fixable) + ")").c_str())) {
				_defer([this, doc]() {
					if (std::find(script_docs.begin(), script_docs.end(), doc) != script_docs.end()) {
						_fix_script(doc, true);
					}
				});
			}
			ImGui::SetItemTooltip("Applique la correction proposée pour chaque problème.\nCtrl+Z annule tout d'un coup.");
		}
	}
	{
		const bool automatic = pref_code_theme.empty() || pref_code_theme == "Automatique";
		String right = "Ligne " + itos((int64_t)cursor.line + 1) + ", colonne " + itos((int64_t)cursor.index + 1);
		if (doc->editor.GetNumberOfCursors() > 1) {
			right += "   " + itos((int64_t)doc->editor.GetNumberOfCursors()) + " curseurs";
		}
		right += "   " + CodeLanguages::name_for(doc->language);
		right += doc->editor.IsInsertSpacesOnTabs() ? "   Espaces" : "   Tabulations";
		right += "   " + String(automatic ? "Thème automatique" : pref_code_theme.c_str());
		ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize(right.c_str()).x));
		ImGui::TextDisabled("%s", right.c_str());
	}
	ImGui::End();

	if (close_index >= 0) {
		_defer([this, close_index]() { _close_script(close_index); });
	}
	_sync_script_state();
}
