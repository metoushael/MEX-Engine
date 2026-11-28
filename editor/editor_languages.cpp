// Fenêtre « Langages de script » (menu Aide) : pour Lua, JavaScript, Python et C#, MEX se sert
// des outils installés sur l'ordinateur. La fenêtre montre ceux qu'il a trouvés et permet
// d'indiquer un emplacement.
#include "editor_node.h"
#include "editor_i18n.h"

#include "core/string/ustring.h"
#include "modules/pont/pont.h"

#include "editor_ui.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

using namespace EditorUI;

void EditorNode::_draw_languages() {
	// Cases de saisie : une par langage, plus « mono » (qui lance les programmes C# hors de Windows).
	static const char *const KEYS[] = { "lua", "node", "python", "csc", "mono" };
	const int key_count = 5;
	if (languages_open) {
		languages_open = false;
		for (int i = 0; i < key_count; i++) {
			language_fields[i] = Pont::get_tool_setting(KEYS[i]);
		}
		ImGui::OpenPopup("Langages de script###Languages");
	}
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(std::min(ES(760), ImGui::GetMainViewport()->Size.x - ES(40)), 0.0f), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal("Langages de script###Languages", nullptr, ImGuiWindowFlags_NoSavedSettings)) {
		return;
	}
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextUnformatted("MexScript (.mx) est intégré à MEX et n'a besoin de rien. Pour Lua, JavaScript, Python et C#, MEX lance les outils installés sur cet ordinateur : le jeu, une fois exporté, en a besoin aussi sur l'ordinateur du joueur.");
	ImGui::PopTextWrapPos();
	ImGui::Spacing();
	bool apply = false;
	if (ImGui::BeginTable("##languages", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
		ImGui::TableSetupColumn("Langage", ImGuiTableColumnFlags_WidthFixed, ES(120));
		ImGui::TableSetupColumn("Outil trouvé", ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableSetupColumn("Emplacement de l'outil, pour l'imposer", ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableHeadersRow();
		for (int i = 0; i < Pont::LANG_MAX; i++) {
			const Pont::LanguageInfo &info = Pont::get_language_info((Pont::Language)i);
			const Pont::Tool &tool = Pont::get_tool((Pont::Language)i);
			ImGui::PushID(i);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::AlignTextToFramePadding();
			ImGui::Text("%s (.%s)", info.name, info.extension);
			ImGui::TableNextColumn();
			ImGui::AlignTextToFramePadding();
			ImGui::PushTextWrapPos(0.0f);
			if (tool.found) {
				ImGui::TextColored(col(palette.success), ICON_CHECK "  %s", tool.version.c_str());
				const String &program = tool.compiler.empty() ? tool.program : tool.compiler;
				ImGui::TextDisabled("%s", program.c_str());
			} else {
				ImGui::TextColored(col(palette.warning), ICON_WARNING "  %s", tool.problem.c_str());
				ImGui::TextDisabled("À installer : %s. %s", info.tool_name, info.install_hint);
			}
			ImGui::PopTextWrapPos();
			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(-1.0f);
			apply = ImGui::InputTextWithHint("##path", (i == Pont::LANG_CSHARP ? TR("compilateur : recherche automatique") : TR("recherche automatique")).c_str(), &language_fields[i], ImGuiInputTextFlags_EnterReturnsTrue) || apply;
#ifndef _WIN32
			if (i == Pont::LANG_CSHARP) {
				ImGui::SetNextItemWidth(-1.0f);
				apply = ImGui::InputTextWithHint("##mono", ("mono : " + TR("recherche automatique")).c_str(), &language_fields[4], ImGuiInputTextFlags_EnterReturnsTrue) || apply;
			}
#endif
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	ImGui::Spacing();
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("Après une installation, appuyez sur « Rechercher à nouveau ». Les scripts de ces langages sont vérifiés à chaque enregistrement ; pour C#, tous les fichiers .cs du projet sont compilés ensemble.");
	ImGui::PopTextWrapPos();
	ImGui::Spacing();
	if (ImGui::Button(ICON_REFRESH "  Rechercher à nouveau", ImVec2(ES(210), 0)) || apply) {
		for (int i = 0; i < key_count; i++) {
			const String value = str_strip(language_fields[i]);
			if (value != Pont::get_tool_setting(KEYS[i])) {
				Pont::set_tool_setting(KEYS[i], value);
			}
		}
		for (int i = 0; i < Pont::LANG_MAX; i++) {
			Pont::get_tool((Pont::Language)i, true);
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("Guide des langages", ImVec2(ES(180), 0))) {
		ImGui::CloseCurrentPopup();
		_open_doc_page("docs/langages.md");
	}
	ImGui::SameLine();
	if (ImGui::Button("Fermer", ImVec2(ES(120), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}
