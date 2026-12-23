#include "main.h"

#include "core/input/input_event.h"
#include "core/input/keyboard.h"
#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/io/file_access.h"
#include "core/io/pack.h"
#include "core/os/os.h"
#include "core/debug_monitor.h"
#include "core/register_core_types.h"
#include "core/string/ustring.h"
#include "main/game_runner.h"
#include "main/licences.h"
#include "modules/mexscript/mexscript.h"
#include "modules/pont/pont.h"
#include "scene/main/scene_tree.h"
#include "main/mex_logo.gen.h"
#include "main/mex_splash.gen.h"
#include "scene/register_scene_types.h"
#include "scene/resources/texture.h"
#include "servers/audio_server.h"
#include "servers/display_server.h"
#include "servers/physics_server_2d.h"
#include "servers/physics_server_3d.h"
#include "servers/rendering_server.h"
#include "servers/rendering_server_3d.h"

#ifdef TOOLS_ENABLED
#include "editor/editor_node.h"
#endif

#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <fstream>
#include <functional>
#include <SDL.h>
namespace fs = std::filesystem;
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <io.h>
#include <cstdio>
#include <string>
#include <vector>
#endif

namespace {

struct CommandLine {
	String project_path;
	String scene;
	bool editor = false;
	bool show_help = false;
	String main_pack;
	bool show_version = false;
	bool show_licences = false;
	bool hidden = false;
	String export_preset; // --export : nom du préréglage, ou « * »
	String pack_path;    // --pack : dossier du projet à empaqueter en .pck (moteur nu)
	String pack_output;  // --pack : archive .pck de sortie
	std::vector<String> embed_templates; // --incorporer-modeles <sortie> <système>=<fichier>...
	String install_templates; // --installer-modeles <paquet.tpz>
	int quit_after = -1; // nombre d'images avant de quitter (tests)
	// Fenêtre du jeu imposée par la ligne de commande (l'éditeur s'en sert pour « Lancer »).
	int window_width = 0, window_height = 0; // --resolution LxH
	bool has_position = false;
	int window_x = 0, window_y = 0; // --position X,Y
	int window_mode = -1; // 0 fenêtre, 1 maximisée, 2 plein écran ; -1 : paramètres du projet
	int always_on_top = -1; // -1 : paramètres du projet
	bool no_splash = false; // --sans-demarrage
	bool editor_output = false; // --sortie-editeur
	String screenshot;
};

void print_help() {
	print_line("MEX - Metoushela Engine X " MEX_VERSION);
	print_line("Fenêtre du jeu : --resolution <L>x<H>, --position <x>,<y>, --windowed, --maximized,");
	print_line("  --fullscreen, --always-on-top, --sans-demarrage (pas d'écran de démarrage).");
	print_line("Utilisation : mex [options] [scene.scn]");
	print_line("");
	print_line("  -e, --editor          Ouvre l'éditeur.");
	print_line("  --path <dossier>      Dossier du projet (contenant project.mex).");
	print_line("  --main-pack <f.pck>   Lance le jeu contenu dans une archive exportée.");
	print_line("  --quit-after <n>      Quitte après n images.");
	print_line("  --screenshot <f.bmp>  Enregistre une capture de la dernière image.");
	print_line("  --hidden              N'affiche pas la fenêtre.");
	print_line("  --export <préréglage> Exporte le projet (--path) avec ce préréglage d'export_presets.cfg,");
	print_line("                        sans ouvrir de fenêtre. « * » : tous les préréglages.");
	print_line("  --pack <dossier> <sortie.pck> Empaquette le projet (dossier contenant project.mex)");
	print_line("                        en une archive .pck autonome, sans ouvrir de fenêtre.");
	print_line("  --installer-modeles <paquet.tpz>   Installer un paquet de modèles d'exportation.");
	print_line("  --incorporer-modeles <sortie> <système>=<mex-jeu> [...]");
	print_line("                        Écrit une copie de l'éditeur qui contient ces modèles d'export");
	print_line("                        (windows-x86_64, linux-x86_64, macos-universal, web-wasm32, android) : un seul");
	print_line("                        fichier. « editeur=<mex> » part de l'éditeur d'un autre système.");
	print_line("  --sans-echec          Mode de compatibilité pour cette fois : barre de titre du");
	print_line("                        système et pilote de rendu le plus sûr (sans 3D).");
	print_line("  --version             Affiche la version.");
	print_line("  --licences            Affiche les licences des composants utilisés.");
	print_line("  -h, --help            Affiche cette aide.");
	print_line("");
	print_line("Sans option, lance la scène principale du projet du dossier courant ;");
	print_line("s'il n'y a pas de projet, ouvre l'éditeur (si disponible).");
}

bool parse_command_line(int p_argc, char **p_argv, CommandLine &r_cmd) {
	for (int i = 1; i < p_argc; i++) {
		const String arg = p_argv[i];
		auto next = [&](String &r_value) -> bool {
			if (i + 1 >= p_argc) {
				print_error("Valeur manquante après l'option " + arg + ".");
				return false;
			}
			r_value = p_argv[++i];
			return true;
		};
		if (arg == "-e" || arg == "--editor") {
			r_cmd.editor = true;
		} else if (arg == "-h" || arg == "--help") {
			r_cmd.show_help = true;
		} else if (arg == "--version") {
			r_cmd.show_version = true;
		} else if (arg == "--licences") {
			r_cmd.show_licences = true;
		} else if (arg == "--hidden") {
			r_cmd.hidden = true;
		} else if (arg == "--installer-modeles") {
			if (!next(r_cmd.install_templates)) {
				return false;
			}
		} else if (arg == "--incorporer-modeles") {
			// Tous les arguments suivants : le fichier produit, puis les modèles.
			while (i + 1 < p_argc) {
				r_cmd.embed_templates.push_back(p_argv[++i]);
			}
			if (r_cmd.embed_templates.size() < 2) {
				print_error("--incorporer-modeles <sortie> <système>=<fichier> [...]");
				return false;
			}
		} else if (arg == "--export" || arg == "--export-release") {
			if (!next(r_cmd.export_preset)) {
				return false;
			}
		} else if (arg == "--pack") {
			if (!next(r_cmd.pack_path) || !next(r_cmd.pack_output)) {
				print_error("--pack <dossier> <sortie.pck>");
				return false;
			}
		} else if (arg == "--sans-echec" || arg == "--safe-mode") {
			// Lues par l'éditeur et par DisplayServer ; les préférences ne sont pas modifiées.
			SDL_setenv("MEX_EDITOR_TITLE_BAR", "systeme", 1);
			SDL_setenv("MEX_RENDER_DRIVER", DisplayServer::get_compatible_render_driver().c_str(), 1);
		} else if (arg == "--resolution" || arg == "--position") {
			String value;
			if (!next(value)) {
				return false;
			}
			int a = 0, b = 0;
			if (sscanf(value.c_str(), arg == "--resolution" ? "%dx%d" : "%d,%d", &a, &b) != 2) {
				print_error(arg == "--resolution" ? "--resolution <largeur>x<hauteur>, par exemple 1280x720" : "--position <x>,<y>, par exemple 100,80");
				return false;
			}
			if (arg == "--resolution") {
				r_cmd.window_width = std::max(a, 64);
				r_cmd.window_height = std::max(b, 64);
			} else {
				r_cmd.has_position = true;
				r_cmd.window_x = a;
				r_cmd.window_y = b;
			}
		} else if (arg == "--windowed" || arg == "--fenetre") {
			r_cmd.window_mode = 0;
		} else if (arg == "--maximized" || arg == "--maximisee") {
			r_cmd.window_mode = 1;
		} else if (arg == "--fullscreen" || arg == "--plein-ecran") {
			r_cmd.window_mode = 2;
		} else if (arg == "--always-on-top" || arg == "--toujours-visible") {
			r_cmd.always_on_top = 1;
		} else if (arg == "--sans-demarrage" || arg == "--no-splash") {
			r_cmd.no_splash = true;
		} else if (arg == "--sortie-editeur") {
			r_cmd.editor_output = true;
			print_set_single_stream(true);
		} else if (arg == "--path") {
			if (!next(r_cmd.project_path)) {
				return false;
			}
		} else if (arg == "--main-pack") {
			if (!next(r_cmd.main_pack)) {
				return false;
			}
		} else if (arg == "--quit-after") {
			String value;
			if (!next(value)) {
				return false;
			}
			r_cmd.quit_after = atoi(value.c_str());
		} else if (arg == "--screenshot") {
			if (!next(r_cmd.screenshot)) {
				return false;
			}
		} else if (!arg.empty() && arg[0] == '-') {
			print_error("Option inconnue : " + arg);
			return false;
		} else {
			r_cmd.scene = arg;
		}
	}
	return true;
}

// Scénario d'entrées simulées pour les tests automatiques du jeu (variable MEX_TEST_SCRIPT).
// Une commande par ligne : « <image> <commande> [arguments] », coordonnées en pixels du jeu.
//   move x y | down [bouton] | up [bouton] | click [bouton]
//   keydown <touche> | keyup <touche> | key <touche> | text <texte>
//   shot <fichier.bmp>
struct GameTestCommand {
	int frame = 0;
	String name;
	std::vector<String> args;
	String rest;
};

std::vector<GameTestCommand> load_game_test_script() {
	std::vector<GameTestCommand> commands;
	const char *path = SDL_getenv("MEX_TEST_SCRIPT");
	if (!path || !*path) {
		return commands;
	}
	std::ifstream file(path);
	std::string line;
	while (std::getline(file, line)) {
		std::istringstream in(line);
		GameTestCommand command;
		if (!(in >> command.frame >> command.name) || command.name[0] == '#') {
			continue;
		}
		std::getline(in, command.rest);
		const size_t start = command.rest.find_first_not_of(' ');
		command.rest = start == std::string::npos ? "" : command.rest.substr(start);
		std::istringstream args(command.rest);
		std::string arg;
		while (args >> arg) {
			command.args.push_back(arg);
		}
		commands.push_back(command);
	}
	return commands;
}

void run_game_test_commands(const std::vector<GameTestCommand> &p_commands, int p_frame, bool p_after_render, GameRunner &p_runner, Vector2 &r_mouse) {
	for (const GameTestCommand &command : p_commands) {
		if (command.frame != p_frame) {
			continue;
		}
		const String &name = command.name;
		if (name == "shot") {
			if (p_after_render && !command.args.empty()) {
				DisplayServer::get_singleton()->save_screenshot(command.args[0]);
			}
			continue;
		}
		if (p_after_render) {
			continue;
		}
		auto mouse_button = [&](bool p_pressed) {
			Ref<InputEventMouseButton> ev;
			ev.instantiate();
			ev->set_position(r_mouse);
			ev->set_button_index(command.args.empty() ? 1 : std::atoi(command.args[0].c_str()));
			ev->set_pressed(p_pressed);
			p_runner.push_input(ev);
		};
		auto key = [&](bool p_pressed) {
			if (command.args.empty()) {
				return;
			}
			Ref<InputEventKey> ev;
			ev.instantiate();
			ev->set_keycode(input_code_from_name(command.args[0]));
			ev->set_pressed(p_pressed);
			p_runner.push_input(ev);
		};
		if (name == "move" && command.args.size() >= 2) {
			const Vector2 pos((real_t)std::atof(command.args[0].c_str()), (real_t)std::atof(command.args[1].c_str()));
			Ref<InputEventMouseMotion> ev;
			ev.instantiate();
			ev->set_position(pos);
			ev->set_relative(pos - r_mouse);
			r_mouse = pos;
			p_runner.push_input(ev);
		} else if (name == "finger" && command.args.size() >= 4) {
			// finger <numéro> down|up|move <x> <y> : un vrai événement tactile de SDL.
			const Size2 window = DisplayServer::get_singleton()->window_get_logical_size();
			SDL_Event ev;
			SDL_zero(ev);
			ev.type = command.args[1] == "down" ? SDL_FINGERDOWN : (command.args[1] == "up" ? SDL_FINGERUP : SDL_FINGERMOTION);
			ev.tfinger.touchId = 1;
			ev.tfinger.fingerId = std::atoi(command.args[0].c_str()) + 100;
			ev.tfinger.x = (float)std::atof(command.args[2].c_str()) / std::max(window.x, (real_t)1);
			ev.tfinger.y = (float)std::atof(command.args[3].c_str()) / std::max(window.y, (real_t)1);
			ev.tfinger.pressure = 1.0f;
			SDL_PushEvent(&ev);
		} else if (name == "down") {
			mouse_button(true);
		} else if (name == "up") {
			mouse_button(false);
		} else if (name == "click") {
			mouse_button(true);
			mouse_button(false);
		} else if (name == "keydown") {
			key(true);
		} else if (name == "keyup") {
			key(false);
		} else if (name == "key") {
			key(true);
			key(false);
		} else if (name == "text") {
			Ref<InputEventKey> ev;
			ev.instantiate();
			ev->set_keycode(KEY_NONE);
			ev->set_pressed(true);
			ev->set_text(command.rest);
			p_runner.push_input(ev);
		} else {
			print_warning("Scénario de test : commande inconnue '" + name + "'.");
		}
	}
}

int run_game(const CommandLine &p_cmd) {
	DisplayServer *display = DisplayServer::get_singleton();
	RenderingServer *rs = RenderingServer::get_singleton();
	Engine *engine = Engine::get_singleton();
	OS *os = OS::get_singleton();

	const int width = (int)GLOBAL_GET("display/width").as_int();
	const int height = (int)GLOBAL_GET("display/height").as_int();
	display->set_logical_size(width, height);
	if (p_cmd.always_on_top >= 0 ? p_cmd.always_on_top == 1 : GLOBAL_GET("display/always_on_top").as_bool()) {
		SDL_SetWindowAlwaysOnTop(display->get_window(), SDL_TRUE);
	}
	if (p_cmd.has_position && p_cmd.window_mode <= 0) {
		SDL_SetWindowPosition(display->get_window(), p_cmd.window_x, p_cmd.window_y);
	}
	// Téléphone, tablette : orientation et veille de l'écran (sans effet sur ordinateur).
	{
		const String orientation = GLOBAL_GET("mobile/orientation").as_string();
		const char *allowed = "LandscapeLeft LandscapeRight";
		if (orientation == "portrait") {
			allowed = "Portrait";
		} else if (orientation == "sensor_portrait") {
			allowed = "Portrait PortraitUpsideDown";
		} else if (orientation == "sensor") {
			allowed = "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown";
		} else if (orientation == "landscape") {
			allowed = "LandscapeLeft LandscapeRight";
		}
		SDL_SetHint(SDL_HINT_ORIENTATIONS, allowed);
		if (GLOBAL_GET("mobile/keep_screen_on").as_bool()) {
			SDL_DisableScreenSaver();
		}
	}
	const int max_fps = (int)GLOBAL_GET("display/max_fps").as_int();
	// Input.set_mouse_mode() : curseur masqué ou capturé (caméra à la souris).
	Input::get_singleton()->set_mouse_mode_handler([](int p_mode) {
		SDL_SetRelativeMouseMode(p_mode == Input::MOUSE_MODE_CAPTURED ? SDL_TRUE : SDL_FALSE);
		SDL_ShowCursor(p_mode == Input::MOUSE_MODE_VISIBLE ? SDL_ENABLE : SDL_DISABLE);
	});

	String scene = p_cmd.scene;
	if (scene.empty()) {
		scene = GLOBAL_GET("application/main_scene").as_string();
	} else if (!str_begins_with(scene, "res://")) {
		scene = "res://" + scene;
	}

	// Écran de démarrage (application/boot_splash/...) : le logo est affiché, puis la scène est
	// chargée, et le logo reste jusqu'à la durée minimale. Jamais pendant les tests automatiques.
	const bool splash_wanted = GLOBAL_GET("application/boot_splash/show").as_bool() && !p_cmd.no_splash && !p_cmd.hidden && p_cmd.quit_after <= 0 && p_cmd.screenshot.empty() && !SDL_getenv("MEX_TEST_SCRIPT");
	Ref<Texture2D> splash_texture;
	if (splash_wanted) {
		splash_texture.instantiate();
		Error splash_err = ERR_FILE_NOT_FOUND;
		const String splash_image = GLOBAL_GET("application/boot_splash/image").as_string();
		if (!splash_image.empty()) {
			splash_err = splash_texture->load_from_file(splash_image);
		}
		if (splash_err != OK) {
			splash_err = splash_texture->load_from_memory(MEX_SPLASH_PNG, MEX_SPLASH_PNG_SIZE);
		}
		if (splash_err != OK) {
			splash_texture.unref();
		}
	}
	const Color splash_color = GLOBAL_GET("application/boot_splash/bg_color").as_color();
	const uint64_t splash_min_usec = (uint64_t)std::clamp((int)GLOBAL_GET("application/boot_splash/minimum_display_time").as_int(), 0, 20000) * 1000u;
	auto draw_splash = [&]() {
		rs->reset_stats();
		rs->set_render_target(RID());
		rs->clear(splash_color);
		if (splash_texture.is_valid()) {
			const float image_width = (float)splash_texture->get_width(), image_height = (float)splash_texture->get_height();
			const float scale = std::min(std::min((float)width * 0.5f / image_width, (float)height * 0.5f / image_height), 2.0f);
			const float w = image_width * scale, h = image_height * scale;
			rs->draw_texture_immediate(Rect2(((float)width - w) * 0.5f, ((float)height - h) * 0.5f, w, h), splash_texture->get_rid());
		}
		display->present();
	};
	// 0 : logo affiché, scène pas encore chargée ; 1 : scène chargée, logo maintenu ; 2 : jeu.
	int splash_stage = splash_wanted ? 0 : 2;
	int splash_frames = 0;
	uint64_t splash_start = 0;
	int start_error = 0;

	GameRunner runner;
	if (!splash_wanted && runner.start(scene, Size2((real_t)width, (real_t)height)) != OK) {
		return 1;
	}

	const bool vsync = GLOBAL_GET("display/vsync").as_bool();
	// Écran tactile : par défaut, SDL double chaque toucher d'un événement de souris (les
	// boutons de l'interface répondent au doigt). Le projet peut le refuser.
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, GLOBAL_GET("input_devices/pointing/emulate_mouse_from_touch").as_bool() ? "1" : "0");
	uint64_t last_ticks = os->get_ticks_usec();
	uint64_t fps_ticks = last_ticks;
	int fps_frames = 0;
	int frame_count = 0;
	bool running = true;

	const std::vector<GameTestCommand> test_commands = load_game_test_script();
	Vector2 test_mouse;

	// Une image du jeu. Sur ordinateur, la boucle plus bas l'appelle sans fin ; dans un
	// navigateur, c'est lui qui l'appelle à chaque rafraîchissement de l'écran.
	auto frame = [&]() {
		if (splash_stage < 2) {
			SDL_Event splash_event;
			while (SDL_PollEvent(&splash_event)) {
				if (splash_event.type == SDL_QUIT) {
					running = false;
				}
			}
			if (splash_frames == 0) {
				splash_start = os->get_ticks_usec();
			}
			draw_splash();
			splash_frames++;
			if (splash_stage == 0 && splash_frames >= 2) {
				// Le logo est à l'écran : chargement de la scène.
				if (runner.start(scene, Size2((real_t)width, (real_t)height)) != OK) {
					start_error = 1;
					running = false;
				}
				splash_stage = 1;
			} else if (splash_stage == 1 && os->get_ticks_usec() - splash_start >= splash_min_usec) {
				splash_stage = 2;
				splash_texture.unref();
				last_ticks = os->get_ticks_usec();
				fps_ticks = last_ticks;
			}
#ifndef __EMSCRIPTEN__
			os->delay_msec(8);
#endif
			return;
		}
		const uint64_t frame_start = os->get_ticks_usec();
		run_game_test_commands(test_commands, frame_count, false, runner, test_mouse);
		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_QUIT) {
				running = false;
				break;
			}
			if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
				Input::get_singleton()->release_all();
				continue;
			}
			if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F11 && !event.key.repeat) {
				display->window_set_fullscreen(!display->window_is_fullscreen());
				continue;
			}
			Ref<InputEvent> ev = DisplayServer::translate_event(event);
			if (ev.is_valid()) {
				runner.push_input(ev);
			}
		}
		if (!running) {
			return;
		}

		const uint64_t now = os->get_ticks_usec();
		double delta = (double)(now - last_ticks) / 1000000.0;
		last_ticks = now;
		if (p_cmd.quit_after > 0) {
			delta = 1.0 / 60.0; // pas déterministe pour les tests
		}

		if (!runner.iterate(delta)) {
			running = false;
		}

		// Fenêtre plus grande que la résolution du projet : la 3D et le texte sont rendus à la
		// taille réelle de l'image (voir SceneTree::set_render_scale).
		if (runner.get_tree()) {
			const Size2 output = display->window_get_size();
			runner.get_tree()->set_render_scale(std::min(output.x / (float)width, output.y / (float)height));
		}

		rs->reset_stats();
		rs->set_render_target(RID());
		runner.draw();

		run_game_test_commands(test_commands, frame_count, true, runner, test_mouse);
		frame_count++;
		const bool last_frame = !running || (p_cmd.quit_after > 0 && frame_count >= p_cmd.quit_after);
		if (last_frame && !p_cmd.screenshot.empty()) {
			if (display->save_screenshot(p_cmd.screenshot) == OK) {
				print_line("Capture enregistrée : " + p_cmd.screenshot);
			}
		}
		display->present();
		if (last_frame) {
			running = false;
		}

		fps_frames++;
		if (now - fps_ticks >= 1000000) {
			engine->set_frames_per_second(fps_frames * 1000000.0 / (double)(now - fps_ticks));
			fps_frames = 0;
			fps_ticks = now;
		}
		// Limite d'images par seconde du projet (display/max_fps) : on attend la fin du temps
		// accordé à l'image, d'abord en dormant, puis en surveillant l'horloge.
#ifdef __EMSCRIPTEN__
		(void)frame_start; // le navigateur règle la cadence : aucune attente ici
#else
		if (max_fps > 0 && p_cmd.quit_after <= 0) {
			const uint64_t budget = 1000000u / (uint64_t)max_fps;
			uint64_t spent = os->get_ticks_usec() - frame_start;
			if (spent + 2000 < budget) {
				os->delay_msec((uint32_t)((budget - spent - 1000) / 1000));
			}
			while ((spent = os->get_ticks_usec() - frame_start) < budget) {
			}
		}
		// Sans synchronisation verticale effective, on évite de saturer le processeur.
		const uint64_t frame_usec = os->get_ticks_usec() - frame_start;
		if (p_cmd.quit_after <= 0 && frame_usec < (vsync ? 2000u : 1000u)) {
			os->delay_msec(vsync ? 8 : 1);
		}
#endif
	};

#ifdef __EMSCRIPTEN__
	(void)vsync;
	// emscripten_set_main_loop ne rend pas la main (dernier argument) : les variables de cette
	// fonction restent donc valides pendant toute la partie.
	static std::function<void()> web_frame;
	web_frame = [&]() {
		if (running) {
			frame();
		}
		if (!running) {
			runner.stop();
			emscripten_cancel_main_loop();
			EM_ASM({ if (Module["mexFin"]) { Module["mexFin"](); } });
		}
	};
	emscripten_set_main_loop([]() { web_frame(); }, max_fps > 0 ? max_fps : 0, 1);
	return 0;
#else
	while (running) {
		frame();
	}

	runner.stop();
	return start_error;
#endif
}

} // namespace

// Repère lu par l'éditeur dans un modèle d'export (EditorExport::get_template_version) : un
// modèle d'une autre version que l'éditeur est refusé, il produirait un jeu différent de celui
// qu'on voit dans l'éditeur (textures absentes, par exemple).
extern const char MEX_TEMPLATE_MARKER[];
const char MEX_TEMPLATE_MARKER[] = "MEX-MODELE-VERSION:" MEX_VERSION ";";

#ifdef __ANDROID__
static String _android_extract_pack();
#endif

// Empaquette un projet (dossier contenant project.mex) en une archive .pck autonome,
// sans fenêtre : --pack <dossier> <sortie.pck>. Réutilise PackedData, comme l'export.
static String _pack_generic(const fs::path &p_path) {
	return str_replace(p_path.lexically_normal().string(), "\\", "/");
}

static Error _pack_project(const String &p_dir, const String &p_output) {
	const fs::path project_dir = fs::u8path(p_dir);
	std::error_code ec0;
	if (!fs::is_directory(project_dir, ec0) || !fs::exists(project_dir / fs::u8path(ProjectSettings::PROJECT_FILE), ec0)) {
		print_error("--pack : « " + p_dir + " » n'est pas un projet MEX (pas de project.mex).");
		return ERR_FILE_CANT_OPEN;
	}
	// Fichiers du projet. Écartés d'office : fichiers et dossiers cachés, archives .pck,
	// export_presets.cfg, le dossier « export » et les dossiers avec un « .mexignore ».
	std::vector<std::pair<String, String>> files;
	uint64_t total_size = 0;
	const fs::path default_export_dir = project_dir / "export";
	std::error_code ec;
	for (fs::recursive_directory_iterator it(project_dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
		const fs::path &path = it->path();
		const String name = path.filename().string();
		std::error_code ec2;
		if (it->is_directory(ec2)) {
			if (fs::equivalent(path, default_export_dir, ec2) || fs::exists(path / ".mexignore", ec2)) {
				it.disable_recursion_pending();
			}
			continue;
		}
		if (!it->is_regular_file(ec2)) {
			continue;
		}
		const String relative = _pack_generic(fs::relative(path, project_dir, ec2));
		const String ext = path_get_extension(name);
		if (relative[0] == '.' || relative.find("/.") != String::npos || ext == "pck" || name == "export_presets.cfg") {
			continue;
		}
		files.push_back(std::make_pair(relative, _pack_generic(path)));
		total_size += (uint64_t)it->file_size(ec2);
	}
	std::sort(files.begin(), files.end());
	if (files.empty()) {
		print_error("--pack : le projet « " + p_dir + " » ne contient aucun fichier à empaqueter.");
		return ERR_FILE_CANT_OPEN;
	}
	if (PackedData::create(p_output, files, false) != OK) {
		print_error("--pack : échec de l'écriture de l'archive « " + p_output + " ».");
		return ERR_FILE_CANT_WRITE;
	}
	print_line("Archive du jeu : " + p_output + " (" + itos(int64_t(files.size())) + " fichiers, " + itos(int64_t((total_size + 1023) / 1024)) + " Ko).");
	return OK;
}

int Main::run(int p_argc, char **p_argv) {
	{
		static const char *volatile marker = MEX_TEMPLATE_MARKER; // gardé dans le binaire
		(void)marker;
	}
	CommandLine cmd;
	if (!parse_command_line(p_argc, p_argv, cmd)) {
		print_help();
		return 2;
	}
	if (cmd.show_help) {
		print_help();
		return 0;
	}
	if (cmd.show_licences) {
		for (int i = 0; i < MEX_LICENCE_COUNT; i++) {
			print_line(String("=== ") + MEX_LICENCES[i].name + " (" + MEX_LICENCES[i].kind + ") ===");
			print_line(MEX_LICENCES[i].text);
		}
		return 0;
	}
	if (cmd.show_version) {
		print_line(MEX_VERSION);
		return 0;
	}

	register_core_types();

	if (!cmd.pack_path.empty()) {
		int result = _pack_project(cmd.pack_path, cmd.pack_output);
		unregister_core_types();
		return result == OK ? 0 : 1;
	}

	if (!cmd.install_templates.empty()) {
		int result = 1;
#ifdef TOOLS_ENABLED
		String message;
		if (EditorExport::install_template_package(cmd.install_templates, message)) {
			print_line(message);
			for (const EditorExport::TemplateInfo &info : EditorExport::get_template_report()) {
				print_line("  " + info.platform + " : " + info.origin + (info.path.empty() ? String() : " (" + info.path + ")"));
			}
			result = 0;
		} else {
			print_error(message);
		}
#else
		print_error("--installer-modeles : cet exécutable ne contient pas l'éditeur.");
#endif
		unregister_core_types();
		return result;
	}
	if (!cmd.embed_templates.empty()) {
		int result = 1;
#ifdef TOOLS_ENABLED
		std::vector<std::pair<String, String>> templates;
		String base_editor = OS::get_singleton()->get_executable_path();
		for (size_t i = 1; i < cmd.embed_templates.size(); i++) {
			const size_t eq = cmd.embed_templates[i].find('=');
			if (eq == String::npos) {
				print_error("--incorporer-modeles : attendu <système>=<fichier>, reçu " + cmd.embed_templates[i]);
				templates.clear();
				break;
			}
			const String id = cmd.embed_templates[i].substr(0, eq);
			if (id == "editeur") {
				// Éditeur d'un autre système (publication : tout est assemblé sur une seule machine).
				base_editor = cmd.embed_templates[i].substr(eq + 1);
				continue;
			}
			templates.push_back({ id, cmd.embed_templates[i].substr(eq + 1) });
		}
		String message;
		if (!templates.empty()) {
			if (EditorExport::embed_templates(base_editor, cmd.embed_templates[0], templates, message)) {
				print_line(message);
				result = 0;
			} else {
				print_error(message);
			}
		}
#else
		print_error("--incorporer-modeles : cet exécutable ne contient pas l'éditeur.");
#endif
		unregister_core_types();
		return result;
	}

	// --- Projet ---
	String project_path = cmd.project_path.empty() ? String(".") : cmd.project_path;

	// Jeu exporté : une archive « <exécutable>.pck » (ou « data.pck ») à côté de l'exécutable
	// est lancée directement, sans éditeur.
	String pack_file = cmd.main_pack;
#ifdef __ANDROID__
	if (pack_file.empty()) {
		pack_file = _android_extract_pack();
		if (pack_file.empty()) {
			print_error("Archive du jeu absente du paquet (assets/jeu.pck).");
			unregister_core_types();
			return 1;
		}
	}
#endif
	if (pack_file.empty() && cmd.project_path.empty() && !cmd.editor) {
		const String executable = OS::get_singleton()->get_executable_path();
		if (!executable.empty() && PackedData::has_embedded_pack(executable)) {
			// Jeu exporté en un seul fichier : l'archive est à la fin de l'exécutable.
			pack_file = executable;
		} else if (!executable.empty()) {
			const String dir = path_get_base_dir(executable);
			const String pck_name = path_get_basename(path_get_file(executable)) + ".pck";
			// À côté de l'exécutable ; dans un paquet « .app » de macOS : Contents/Resources.
			for (const String &candidate : { path_join(dir, pck_name), path_join(dir, "data.pck"), path_join(dir, "../Resources/" + pck_name) }) {
				if (FileAccess::exists(candidate)) {
					pack_file = candidate;
					break;
				}
			}
		}
	}
	if (!pack_file.empty()) {
		const Error err = PackedData::load(pack_file);
		if (err != OK) {
			print_error("Archive de jeu illisible : " + pack_file);
			unregister_core_types();
			return 1;
		}
		project_path = path_get_base_dir(pack_file);
		if (project_path.empty()) {
			project_path = ".";
		}
		cmd.editor = false;
	}

	bool has_project = PackedData::is_loaded() ? FileAccess::exists(String("res://") + ProjectSettings::PROJECT_FILE) : FileAccess::exists(path_join(project_path, ProjectSettings::PROJECT_FILE));
	if (PackedData::is_loaded() && !has_project) {
		print_error("L'archive ne contient pas de projet : " + pack_file);
		unregister_core_types();
		return 1;
	}
	if (!has_project && !cmd.project_path.empty() && !cmd.editor) {
		print_error("Aucun projet trouvé dans '" + project_path + "' (fichier " + String(ProjectSettings::PROJECT_FILE) + " manquant).");
		unregister_core_types();
		return 1;
	}
#ifdef TOOLS_ENABLED
	if (!has_project) {
		cmd.editor = true; // l'éditeur proposera d'ouvrir ou de créer un projet
	}
#else
	if (cmd.editor) {
		print_error("Cet exécutable a été compilé sans l'éditeur.");
		unregister_core_types();
		return 1;
	}
	if (!has_project) {
		print_error("Aucun projet trouvé dans le dossier courant. Utilisez --path <dossier>.");
		unregister_core_types();
		return 1;
	}
#endif
	if (has_project) {
		ProjectSettings::get_singleton()->setup(project_path);
	}
	if (!cmd.export_preset.empty()) {
		// Export en ligne de commande, comme « godot --headless --export-release » : aucune fenêtre.
		int result = 1;
#ifdef TOOLS_ENABLED
		if (!has_project || PackedData::is_loaded()) {
			print_error("--export : indiquez le dossier du projet avec --path.");
		} else {
			const String dir = ProjectSettings::get_singleton()->get_resource_path();
			const std::vector<ExportPreset> presets = EditorExport::load_presets(dir);
			int done = 0;
			result = 0;
			for (const ExportPreset &preset : presets) {
				if (cmd.export_preset != "*" && preset.name != cmd.export_preset) {
					continue;
				}
				String message;
				if (EditorExport::export_preset(dir, preset, message)) {
					print_line(message);
				} else {
					print_error("Export « " + preset.name + " » : " + message);
					result = 1;
				}
				done++;
			}
			if (done == 0) {
				print_error("--export : préréglage « " + cmd.export_preset + " » introuvable dans " + path_join(dir, EditorExport::PRESETS_FILE));
				result = 1;
			}
		}
#else
		print_error("Cet exécutable a été compilé sans l'éditeur : --export est indisponible.");
#endif
		unregister_core_types();
		return result;
	}
	Engine::get_singleton()->set_editor_hint(cmd.editor);

	// --- Serveurs ---
	DisplayServer *display = new DisplayServer;
	RenderingServer *rendering = memnew(RenderingServer);
	RenderingServer3D *rendering_3d = new RenderingServer3D;
	PhysicsServer2D *physics = memnew(PhysicsServer2D);
	PhysicsServer3D *physics_3d = new PhysicsServer3D;
	AudioServer *audio = memnew(AudioServer);
	Engine::get_singleton()->add_singleton("AudioServer", audio);
	Performance::get_singleton()->set_monitor_provider(Performance::RENDER_2D_DRAW_CALLS, [rendering]() { return (double)rendering->get_stat_draw_calls(); });
	Performance::get_singleton()->set_monitor_provider(Performance::RENDER_2D_ITEMS, [rendering]() { return (double)rendering->get_stat_items(); });
	Performance::get_singleton()->set_monitor_provider(Performance::AUDIO_ACTIVE_VOICES, [audio]() { return (double)audio->get_active_voice_count(); });

	DisplayServer::WindowOptions options;
	options.hidden = cmd.hidden;
	if (cmd.editor) {
		options.title = "MEX - Metoushela Engine X";
		options.width = 1440;
		options.height = 860;
		options.resizable = true;
		options.maximized = !cmd.hidden;
		options.vsync = true;
		options.scale_with_screen = true;
		// Taille minimale provisoire : l'éditeur la recalcule selon l'échelle de son interface.
		options.min_width = 720;
		options.min_height = 450;
#ifdef TOOLS_ENABLED
		// Barre de titre intégrée à l'éditeur (préférence), sinon barre sombre du système.
		options.borderless = EditorNode::read_title_bar_preference();
		options.render_driver = EditorNode::read_render_driver_preference();
#endif
	} else {
		options.title = GLOBAL_GET("application/name").as_string();
		options.width = (int)GLOBAL_GET("display/width").as_int();
		options.height = (int)GLOBAL_GET("display/height").as_int();
		options.resizable = GLOBAL_GET("display/resizable").as_bool();
		options.fullscreen = GLOBAL_GET("display/fullscreen").as_bool();
#ifdef __ANDROID__
		// Téléphone, tablette : l'application occupe l'écran ; « immersif » masque en plus la
		// barre d'état et les boutons du système.
		options.fullscreen = GLOBAL_GET("mobile/immersive").as_bool();
		options.resizable = true;
		{
			// SDL choisit l'orientation de l'activité à la création de la fenêtre.
			const String orientation = GLOBAL_GET("mobile/orientation").as_string();
			SDL_SetHint(SDL_HINT_ORIENTATIONS, orientation == "portrait" ? "Portrait" : (orientation == "sensor_portrait" ? "Portrait PortraitUpsideDown" : (orientation == "sensor" ? "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown" : "LandscapeLeft LandscapeRight")));
		}
#endif
		options.borderless = GLOBAL_GET("display/borderless").as_bool();
		options.maximized = GLOBAL_GET("display/maximized").as_bool() && !cmd.hidden;
		options.vsync = GLOBAL_GET("display/vsync").as_bool();
		options.scale_with_screen = true; // la fenêtre garde la même taille apparente sur un écran dense
		// Limite en dessous de laquelle le joueur ne peut pas réduire la fenêtre (jamais plus
		// que la taille de départ), et barre de titre sombre.
		options.min_width = std::min((int)GLOBAL_GET("display/min_width").as_int(), options.width);
		options.min_height = std::min((int)GLOBAL_GET("display/min_height").as_int(), options.height);
		options.dark_title_bar = GLOBAL_GET("display/dark_title_bar").as_bool();
		options.render_driver = GLOBAL_GET("rendering/driver").as_string();
		// Ligne de commande (fenêtre de test ouverte par l'éditeur).
		if (cmd.window_width > 0 && cmd.window_height > 0) {
			options.width = cmd.window_width;
			options.height = cmd.window_height;
			options.min_width = std::min(options.min_width, options.width);
			options.min_height = std::min(options.min_height, options.height);
		}
		if (cmd.window_mode >= 0) {
			options.maximized = cmd.window_mode == 1 && !cmd.hidden;
			options.fullscreen = cmd.window_mode == 2;
			if (cmd.editor_output) {
				options.resizable = true; // fenêtre de test : toujours redimensionnable
			}
		}
	}

	int exit_code = 0;
	if (display->create(options) != OK) {
		print_error("Impossible de créer la fenêtre.");
		exit_code = 1;
	} else {
		rendering->init(display->get_renderer());
		if (has_project && GLOBAL_GET("rendering/texture_filter").as_string() == "nearest") {
			rendering->set_default_texture_filter(RenderingServer::TEXTURE_FILTER_NEAREST);
		}
		// La 3D reste facultative : sans OpenGL, le moteur fonctionne en 2D seulement.
		String backend_3d = GLOBAL_GET("rendering/3d/backend").as_string();
		if (const char *env_backend = std::getenv("MEX_RENDER_BACKEND")) {
			if (env_backend[0] != '\0') {
				backend_3d = String(env_backend);
			}
		}
		rendering_3d->init(display->get_renderer(), (int)GLOBAL_GET("rendering/3d/msaa").as_int(), (int)GLOBAL_GET("rendering/3d/shadow_size").as_int(), backend_3d);
		rendering_3d->set_shadow_distance((float)GLOBAL_GET("rendering/3d/shadow_distance").as_float());
		if (!rendering_3d->is_available() && !cmd.hidden) {
			print_warning("OpenGL indisponible : le rendu 3D est désactivé.");
		}
		if (audio->init() != OK) {
			print_warning("Audio indisponible : le jeu tournera sans son.");
		}
		// Bus audio du projet : [audio] buses = ["Musique", "Effets"] dans project.mex.
		const Array bus_names = GLOBAL_GET("audio/buses").as_array();
		for (int i = 0; i < bus_names.size(); i++) {
			audio->add_bus(bus_names[i].as_string());
		}

		// Icône de la fenêtre : celle du projet (application/icon) pour un jeu, sinon celle de MEX.
		{
			Ref<Texture2D> icon;
			icon.instantiate();
			Error icon_err = ERR_FILE_NOT_FOUND;
			const String project_icon = (has_project && !cmd.editor) ? GLOBAL_GET("application/icon").as_string() : String();
			if (!project_icon.empty()) {
				icon_err = icon->load_from_file(project_icon);
			}
			if (icon_err != OK) {
				icon_err = icon->load_from_memory(MEX_ICON_PNG, MEX_ICON_PNG_SIZE);
			}
			if (icon_err == OK) {
				display->set_icon(icon->get_rgba().data(), icon->get_width(), icon->get_height());
			}
		}

		register_scene_types();
		register_mexscript_types();
		register_pont_types();
		InputMap::get_singleton()->load_from_project_settings();

#ifdef TOOLS_ENABLED
		if (cmd.editor) {
			EditorNode *editor = new EditorNode;
			exit_code = editor->run(has_project, cmd.scene, cmd.quit_after, cmd.screenshot);
			delete editor;
		} else
#endif
		{
			exit_code = run_game(cmd);
		}

		unregister_pont_types();
		unregister_mexscript_types();
		unregister_scene_types();
		audio->finish();
		rendering_3d->finish();
		rendering->finish();
		display->destroy();
	}

	memdelete(audio);
	delete physics_3d;
	memdelete(physics);
	delete rendering_3d;
	memdelete(rendering);
	delete display;
	unregister_core_types();
	SDL_Quit();
	return exit_code;
}

#ifdef __ANDROID__
// Android : l'archive du jeu est un fichier du paquet (assets/jeu.pck), lisible seulement par
// SDL_RWops. Elle est copiée une fois dans le stockage interne de l'application, puis ouverte
// comme sur un ordinateur. « jeu.repere » (écrit à l'export) dit si la copie est à jour.
static String _android_read_asset(const char *p_name) {
	String text;
	if (SDL_RWops *file = SDL_RWFromFile(p_name, "rb")) {
		char buffer[256];
		size_t read = 0;
		while ((read = SDL_RWread(file, buffer, 1, sizeof(buffer))) > 0) {
			text.append(buffer, read);
		}
		SDL_RWclose(file);
	}
	return text;
}

static String _android_extract_pack() {
	const char *storage = SDL_AndroidGetInternalStoragePath();
	if (!storage) {
		return String();
	}
	const String target = String(storage) + "/jeu.pck";
	const String stamp_path = String(storage) + "/jeu.repere";
	const String stamp = _android_read_asset("jeu.repere");
	if (!stamp.empty() && FileAccess::exists(target) && FileAccess::get_file_as_string(stamp_path) == stamp) {
		return target; // déjà copiée, même version du jeu
	}
	SDL_RWops *in = SDL_RWFromFile("jeu.pck", "rb");
	if (!in) {
		return String();
	}
	SDL_RWops *out = SDL_RWFromFile(target.c_str(), "wb");
	if (!out) {
		SDL_RWclose(in);
		return String();
	}
	std::vector<char> buffer(1 << 16);
	size_t read = 0;
	bool ok = true;
	while (ok && (read = SDL_RWread(in, buffer.data(), 1, buffer.size())) > 0) {
		ok = SDL_RWwrite(out, buffer.data(), 1, read) == read;
	}
	SDL_RWclose(in);
	ok = SDL_RWclose(out) == 0 && ok;
	if (!ok) {
		return String();
	}
	FileAccess::write_string(stamp_path, stamp);
	return target;
}
#endif

#ifdef _WIN32
// Sous Windows : rattache la console du terminal qui a lancé le programme (l'exécutable
// est une application graphique, sans console propre), affiche en UTF-8 et relit la
// ligne de commande en Unicode pour accepter les chemins accentués.
static void _windows_attach_console() {
	if (AttachConsole(ATTACH_PARENT_PROCESS)) {
		// Ne remplace pas une sortie déjà redirigée vers un fichier ou un tube.
		if (_fileno(stdout) < 0 || _get_osfhandle(_fileno(stdout)) < 0) {
			freopen("CONOUT$", "w", stdout);
		}
		if (_fileno(stderr) < 0 || _get_osfhandle(_fileno(stderr)) < 0) {
			freopen("CONOUT$", "w", stderr);
		}
	}
	SetConsoleOutputCP(CP_UTF8);
}

int main(int, char **) {
	_windows_attach_console();
	int wide_argc = 0;
	LPWSTR *wide_argv = CommandLineToArgvW(GetCommandLineW(), &wide_argc);
	std::vector<std::string> args;
	for (int i = 0; wide_argv && i < wide_argc; i++) {
		const int length = WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, nullptr, 0, nullptr, nullptr);
		std::string arg(length > 0 ? length - 1 : 0, '\0');
		if (length > 1) {
			WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, &arg[0], length, nullptr, nullptr);
		}
		args.push_back(arg);
	}
	if (wide_argv) {
		LocalFree(wide_argv);
	}
	if (args.empty()) {
		args.push_back("mex");
	}
	std::vector<char *> pointers;
	for (std::string &arg : args) {
		pointers.push_back(&arg[0]);
	}
	pointers.push_back(nullptr);
	return Main::run((int)args.size(), pointers.data());
}
#elif defined(__ANDROID__)
// Android : l'activité Java de SDL (org.libsdl.app.SDLActivity) charge libmain.so et appelle
// SDL_main dans son propre fil d'exécution. Les messages vont dans le journal (adb logcat).
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char **argv) {
	add_print_handler([](PrintLevel p_level, const String &p_text) {
		SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, p_level == PRINT_ERROR ? SDL_LOG_PRIORITY_ERROR : (p_level == PRINT_WARNING ? SDL_LOG_PRIORITY_WARN : SDL_LOG_PRIORITY_INFO), "%s", p_text.c_str());
	});
	char name[] = "mex-jeu";
	char *arguments[] = { name, nullptr };
	const int result = Main::run(1, arguments);
	// Le processus reste en vie après la fin de SDL_main : on le termine, pour qu'un nouveau
	// lancement reparte d'un état propre (variables globales du moteur).
	exit(result);
	return result;
}
#else
int main(int argc, char **argv) {
	return Main::run(argc, argv);
}
#endif
