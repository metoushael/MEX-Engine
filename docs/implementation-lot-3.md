# MEX Engine — Lot d'implémentation 3

Cette livraison s'appuie sur la base `MEX-Engine-main` et conserve l'architecture existante.
Les sources sont détectées par les règles `GLOB_RECURSE` déjà présentes dans CMake.

## Ajouts de ce lot

- `scene/animation/animation_state_machine.*` : machine à états d'animation avec paramètres, transitions et durée de fondu ; `AnimationBlendSpace1D` pour pondérer deux clips voisins.
- `servers/audio/audio_mixer.*` : bus audio, routage hiérarchique, gain, panoramique, mute et solo sur buffers stéréo flottants.
- `core/io/import_pipeline.*` : registre d'importeurs extensible, sélection par format et exécution avec création du dossier de destination.
- `core/io/network/network_packet.*` : sérialisation binaire réseau en big-endian, lecture bornée et chaînes de longueur préfixée.
- `scene/physics/physics_material.h` : matériau physique avec friction/rebond et règles de combinaison.
- Tests ciblés dans `tests/animation`, `tests/audio`, `tests/import`, `tests/networking` et `tests/physics`, enregistrés dans CMake/CTest.

## Vérifications réalisées

Les cinq tests ajoutés ont été compilés individuellement avec GCC 14, C++23, `-Wall -Wextra -Werror`, puis exécutés avec succès.

Une configuration CMake de l'ensemble du moteur a été générée avec la SDL2 vendored et les pilotes X11/Wayland désactivés, car l'environnement de validation ne possède pas les en-têtes X11 `Xext.h`. La compilation globale a commencé et a compilé plusieurs modules, mais a dépassé la fenêtre d'exécution disponible avant la fin. Il ne faut donc pas considérer l'exécutable complet comme validé par ce lot.

## Limites explicites — pas déclarées comme terminées

Ces ajouts constituent des services de base testés, pas une intégration complète de toutes les fonctions proposées dans le cahier des charges :

- le pipeline d'import attend encore les importeurs concrets (textures, modèles, audio) et leur raccordement à l'éditeur/ResourceLoader ;
- l'AudioMixer n'est pas encore raccordé au callback de mixage de l'AudioServer ni à un panneau de mixage éditeur ;
- la machine à états et le blend space ne sont pas encore raccordés à AnimationPlayer/Skeleton3D ni à un graphe visuel éditeur ;
- le codec réseau n'est pas encore un transport HTTP/TLS/WebSocket, un RPC ou une réplication multijoueur ;
- le matériau physique n'ajoute pas de solveur de joints, CCD ou nouvelle géométrie de collision ;
- le renderer du dépôt reste basé sur SDL2_Renderer. Ce lot ne prétend pas fournir OpenGL natif ni Direct3D 12. Aucun backend Vulkan ou Metal n'a été ajouté.

Les systèmes restants du cahier des charges — backends GPU natifs, importeurs complets, joints/CCD, navigation navmesh, IK/retargeting, TLS/WebSocket/RPC, éditeur de plugins/debugger/profiler, particules GPU, terrain/LOD/streaming, texte complexe et panneaux éditeur — restent à développer et à valider par lots.
