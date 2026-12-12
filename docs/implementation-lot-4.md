# MEX Engine — Lot d'implémentation 4

Ce lot ajoute des systèmes runtime supplémentaires sans modifier le renderer SDL2 existant.
Vulkan et Metal restent exclus.

## Navigation polygonale et agents

- `servers/navigation/navigation_mesh.*` : maillage de navigation 2D composé de polygones convexes, validation géométrique, détection des arêtes partagées, activation/désactivation des zones et recherche A* sur le graphe des polygones.
- `servers/navigation/navigation_agent.*` : agent de déplacement déterministe qui suit un chemin, calcule une vélocité désirée et consomme plusieurs segments dans un même pas de simulation.
- Tests ciblés : maillage, obstacles, discontinuités et suivi d'itinéraire.

Limites : le maillage est 2D et les polygones doivent être convexes. Le chemin renvoie les centres des polygones intermédiaires ; le funnel/string-pulling, l'évitement multi-agents et l'intégration automatique aux nœuds de scène/physique restent à faire.

## Plugins natifs

- `core/plugin/plugin_api.h` : ABI C versionnée et indépendante de la STL.
- `core/plugin/plugin_manager.*` : chargement de modules natifs, validation ABI/descripteur, initialisation, détection des doublons, déchargement explicite et déchargement inverse à la destruction du gestionnaire.
- Test exécuté avec un vrai module partagé `.so`. Le même mécanisme utilise `LoadLibrary`/`GetProcAddress` sous Windows.

Limites : aucun sandbox ; un plugin natif possède les mêmes privilèges que le processus. Le gestionnaire n'ajoute pas encore d'interface utilisateur ni de registre de permissions.

## Audio

- Ajout du mode Solo aux bus de `AudioServer` existants, avec conservation du routage des bus isolés vers Master.
- Exposition des méthodes `set_bus_solo` et `is_bus_solo` au système de méthodes/scripts.
- Vérification syntaxique du fichier `servers/audio_server.cpp` réussie avec GCC 14 et SDL2.

## Vérifications

- `test_navigation_mesh` : compilé et exécuté avec C++23, `-Wall -Wextra -Werror`.
- `test_navigation_agent` : compilé et exécuté avec C++23, `-Wall -Wextra -Werror`.
- `test_plugin_manager` : compilé et exécuté contre un module partagé réel.
- CMake reconfiguré avec succès ; la cible CMake `mex-test-plugin` construit le module partagé.
- La compilation globale de `mex_engine` et l'exécution de l'ensemble de CTest ne sont pas encore certifiées dans cet environnement.
