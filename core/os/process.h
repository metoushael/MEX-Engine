#pragma once

#include "core/string/ustring.h"

#include <atomic>
#include <vector>

// Lancement d'un programme externe, sans fenêtre de console, en attendant sa fin.
// Bloquant : à appeler depuis un fil d'exécution secondaire quand le programme peut durer.
namespace Process {

// p_program : nom (cherché dans le PATH) ou chemin. p_stdin est envoyé sur l'entrée standard
// (moins de 60 Ko), r_output reçoit la sortie standard, r_errors la sortie d'erreur.
// p_working_dir : dossier de travail du programme (vide : celui de MEX).
// p_cancel, s'il passe à true, arrête le programme. Renvoie false s'il n'a pas pu démarrer.
bool run(const String &p_program, const std::vector<String> &p_arguments, const String &p_stdin, String *r_output, String *r_errors, int *r_exit_code, const std::atomic<bool> *p_cancel = nullptr, const String &p_working_dir = String());

// Programme externe gardé ouvert, avec lequel on échange des lignes de texte : MEX écrit sur
// son entrée standard et lit sa sortie standard. Sert au pont vers les langages installés
// sur l'ordinateur (modules/pont). La sortie d'erreur du programme va dans un fichier.
class Channel {
	struct Data;
	Data *data = nullptr;
	String buffer; // octets lus, pas encore rendus
	bool closed = true;

	// Lit ce qui arrive, au plus p_timeout_ms ; false si rien n'est arrivé (délai ou fermeture).
	bool _fill(int p_timeout_ms);

public:
	// p_program : nom (cherché dans le PATH) ou chemin. p_error_file : fichier qui reçoit la
	// sortie d'erreur (vide : celle de MEX). Renvoie false si le programme n'a pas démarré.
	bool start(const String &p_program, const std::vector<String> &p_arguments, const String &p_working_dir = String(), const String &p_error_file = String());
	bool is_open() const { return !closed; }
	// Envoie la ligne, suivie d'un saut de ligne. false : le programme s'est arrêté.
	bool write_line(const String &p_line);
	// Attend une ligne (rendue sans saut de ligne). false : délai dépassé, ou programme
	// arrêté (is_open() devient alors faux).
	bool read_line(String &r_line, int p_timeout_ms);
	// Ferme l'entrée du programme, lui laisse un instant pour finir, puis l'arrête.
	void stop();

	Channel() {}
	~Channel() { stop(); }
	Channel(const Channel &) = delete;
	Channel &operator=(const Channel &) = delete;
};

} // namespace Process
