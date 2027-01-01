# MEX Engine — mise à jour des outils de l'éditeur

Cette mise à jour ajoute les espaces de travail Dear ImGui suivants. Les sources sont incluses automatiquement par `MEX_EDITOR_SOURCES` (`file(GLOB_RECURSE ... editor/*.cpp)`).

## Modules ajoutés

- `editor/import/editor_import_dock.h/.cpp` : file d'attente d'import, ajout de chemins, dépôt `MEX_FILE`, options d'import génériques.
- `editor/audio/editor_audio_mixer.h/.cpp` : mixeur relié au véritable `AudioServer` (bus, volume dB, mute, solo, bypass, effets et nombre de voix).
- `editor/animation/editor_animation_graph.h/.cpp` : graphe d'états et transitions manipulable, fenêtre d'aperçu séparée, lecture/pause, vitesse, position et blend.
- `editor/material/editor_material.h/.cpp` : panneau PBR de réglage et aperçu graphique, canaux de texture.
- `editor/debugger/editor_debugger.h/.cpp` et `editor/debugger/editor_breakpoints.h/.cpp` : fenêtres de session de débogage et gestion de points d'arrêt.
- `editor/profiler/editor_profiler.h/.cpp` : tableau des mesures réellement enregistrées par `mex::profiling::Profiler`.
- `editor/profiler/editor_memory_profiler.h/.cpp` : statistiques réellement exposées par `MemoryManager`.
- `editor/plugins/editor_plugin_manager.h/.cpp` : chargement/déchargement réel via `mex::plugin::PluginManager`.

Les panneaux sont appelés depuis `EditorNode` et leurs fenêtres sont ajoutées à la disposition initiale de docking.

## Limites fonctionnelles explicites

- Le mixeur audio et le gestionnaire d'extensions appellent des API runtime existantes.
- Le profileur CPU affiche les scopes `MEX_PROFILE_SCOPE`/`ProfileScope` réellement enregistrés. Le profileur mémoire ne mesure que les allocations qui passent par `MemoryManager`.
- Le graphe d'animation et sa fenêtre de prévisualisation constituent l'interface d'édition et de prototypage. Ils ne pilotent pas encore un `AnimationTree`/squelette/maillage réel. Le dock Animation déjà présent dans MEX reste conservé.
- Le dock d'import prépare une file et ses options, mais l'exécution de l'import doit être raccordée aux importeurs de ressources.
- Les fenêtres Debugger/Breakpoints fournissent la gestion visuelle locale ; le protocole d'attachement au runtime et l'interception effective des points d'arrêt restent à connecter.
- L'éditeur de matériau fournit les contrôles et un aperçu indicatif ; la liaison à une ressource Material et au pipeline de compilation shader reste à faire.
- `editor/material/editor_shader_graph.h/.cpp` est volontairement reporté, conformément à la mention « phase ultérieure » de la demande.

## Vérifications réalisées

- Les 9 nouveaux fichiers `.cpp` ont été compilés individuellement avec GCC en C++23 et les include paths du projet.
- `editor/editor_node.h` a été compilé dans une unité de vérification, confirmant l'intégration des états et déclarations.
- La compilation de `editor/editor_node.cpp` n'a pas pu être effectuée dans cet environnement car les en-têtes SDL2 (`SDL.h`) ne sont pas installés dans l'environnement de vérification.
- Aucun build CMake/MSVC complet ni test visuel interactif de l'éditeur n'est revendiqué.
