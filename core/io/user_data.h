// Données du joueur : dossier « user:// » et accès aux fichiers depuis les scripts.
//
//   FileAccess.write_string("user://partie.json", JSON.stringify(partie))
//   if FileAccess.file_exists("user://partie.json"):
//       partie = JSON.parse_string(FileAccess.get_file_as_string("user://partie.json"))
#pragma once

#include "core/object/object.h"

// Dossier réel de « user:// », sans barre finale. Il dépend du système et du nom du jeu
// (application/name, ou application/user_dir_name s'il est donné).
String user_data_dir();
// Impose le dossier (Android : le stockage interne de l'application).
void set_user_data_dir(const String &p_dir);

class FileAccessSingleton : public Object {
	GDCLASS(FileAccessSingleton, Object)

protected:
	static void _bind_methods();

public:
	bool file_exists(const String &p_path);
	String get_file_as_string(const String &p_path);
	bool write_string(const String &p_path, const String &p_text);
	bool remove(const String &p_path);
	String get_user_data_dir();
};
