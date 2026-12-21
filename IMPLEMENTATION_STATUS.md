# MEX Engine — état d'implémentation consolidé

Base : MEX Engine 0.16.0 fourni par l'utilisateur. Cette archive contient le lot initial et le lot 2.

## Fonctionnalités ajoutées dans les lots fournis

- Job System : pool partagé, soumission de jobs, futures, attente idle, arrêt propre.
- MemoryManager : allocation alignée et statistiques d'allocations / mémoire vivante / pic / cumul.
- ArenaAllocator : allocation linéaire, alignement, reset et dépassement contrôlé.
- Profiler CPU : mesures RAII thread-safe, agrégation par nom de scope.
- ResourceCache : cache générique thread-safe à références faibles.
- SaveGame : format binaire versionné, signature, taille maximale contrôlable et écriture via fichier temporaire.
- NavigationServer grille : A* 4/8 directions, prévention des coupes diagonales de coins.
- Tests unitaires autonomes ajoutés pour ces systèmes.

## Backends graphiques — statut exact

- Vulkan : non implémenté, conformément à la demande.
- Metal : non implémenté, conformément à la demande.
- OpenGL 4.6 : non implémenté dans cette archive. Le moteur d'origine conserve son chemin de rendu SDL2 / OpenGL historique.
- Direct3D 12 : non implémenté dans cette archive. Le pilote SDL Direct3D 11 n'est pas un backend natif D3D12.

## Validation effectuée

Les tests isolés C++23 suivants ont été compilés et exécutés avec GCC 14.2 : MemoryManager/ArenaAllocator, Profiler, NavigationServer, SaveGame, ResourceCache et JobScheduler. Tous ont réussi.

La configuration CMake globale a été tentée, mais SDL2 embarquée exige les en-têtes système X11 `Xext.h` / paquet `libxext-dev`, absent de l'environnement. La compilation intégrale du moteur et l'intégration dans l'éditeur ne sont donc pas certifiées.

## Travaux encore nécessaires du cahier des charges

- Backend OpenGL moderne et backend natif Direct3D 12, avec gestion des ressources GPU, shaders, pipelines, render passes et validation sur matériel réel.
- Import pipeline complet (textures, modèles, audio, métadonnées, dépendances, hot reload) et intégration Editor.
- Physique : joints 2D/3D, formes convexes/concaves, maillages et CCD 3D. Un CCD par sous-pas est maintenant disponible en 2D (détails plus bas).
- Navigation navmesh 2D/3D, régions, agents, évitement et intégration SceneTree/Physics.
- Canvas spatial du graphe; AnimationTree, états/transitions, édition des samples et données sérialisables des blend spaces, retargeting, évaluation de pose squelettique, IK et method tracks 2D sont disponibles à des degrés différents (détails plus bas).
- Audio mixer, bus, effets et spatialisation étendus.
- HTTP/TLS/WebSocket, RPC, réplication multijoueur.
- Shaping de texte, fallback fonts, HarfBuzz et bidi.
- Plugin API, debugger de scripts, panneaux Editor, memory profiler UI, export dependency scanner.
- Streaming de monde, terrain, LOD, occlusion et particules GPU.

## Navigation de scène — raccordement ajouté pendant cette session

- `NavigationRegion2D` expose le maillage polygonal existant à la scène, accepte des polygones convexes locaux et retourne les chemins en coordonnées globales.
- `NavigationAgent2D` découvre une région par ses parents, suit les points du chemin et fournit une vitesse souhaitée au contrôleur physique sans déplacer le corps lui-même.
- Les types sont enregistrés dans `register_scene_types.cpp` ; `tests/navigation/test_navigation_scene.cpp` couvre les chemins, transforms de région, activation des polygones et entrées invalides.
- Le test n'a pas été compilé ni exécuté, conformément à la demande de laisser la compilation à Visual Studio.
- Restent notamment le navmesh 3D, la génération automatique depuis les collisions et l'évitement multi-agents.

Les nouveaux services sont des briques de runtime autonomes ; ils ne signifient pas que toutes les intégrations Editor/SceneTree/Renderer sont déjà réalisées.


## Lot 4 — ajouts récents

- NavigationMesh 2D polygonale convexe avec graphe de voisinage et A* ; NavigationAgent2D pour suivre les chemins. Tests isolés réussis.
- PluginManager natif avec ABI C versionnée, chargement/déchargement multiplateforme, validation et test avec module partagé réel. Cible CMake du module construite.
- AudioServer : mode Solo ajouté aux bus, en préservant la chaîne de routage jusqu'à Master ; syntaxe vérifiée.
- Détails et limites : `docs/implementation-lot-4.md`.

Le lot 4 ne complète pas les backends GPU, le réseau sécurisé/multijoueur, le shaping de texte, l'IK/retargeting, le terrain/streaming, ni les interfaces éditeur. La compilation intégrale et CTest complet restent à valider.

## Lot 5 — importeurs concrets

- Importeur Wavefront OBJ : validation des sommets, faces et indices, copie de la source et métadonnées (nombre de sommets/faces).
- Importeur WAV : validation RIFF/WAVE, chunks, PCM/IEEE float, fréquence, canaux, profondeur et alignement ; copie de la source et métadonnées audio.
- Enregistrement via `register_builtin_importers(ImportRegistry&)`.
- Test autonome des deux importeurs réussi avec GCC C++23 et avertissements stricts.
- Limite : les importeurs valident et copient les sources ; la conversion vers des formats runtime décodés reste à faire. Le raccordement à l'Editor Import Dock a été ajouté dans la session Codex ci-dessous.


## Lot 6 — importeur de textures (validation de source)

- Importeur d'images PNG, JPEG, BMP et TGA ajouté au registre natif.
- Contrôle des signatures/en-têtes, des dimensions, des limites de taille et des segments JPEG ; copie vers la destination avec métadonnées format/dimensions/taille.
- Test PNG 1x1 ajouté et test autonome des importeurs OBJ/WAV/PNG compilé avec GCC C++23, `-Wall -Wextra -Werror`, puis exécuté avec succès.
- Limite importante : cet importeur valide et copie le fichier source ; il ne décode pas encore les pixels en ressource GPU/runtime. Le raccordement à l'Editor Import Dock est décrit ci-dessous.

## Suite de l'implémentation — session Codex

- L'Editor Import Dock appelle maintenant le registre des importeurs intégrés pour valider les images, OBJ et WAV ; les autres fichiers et dossiers gardent le flux de copie existant.
- `ImportPipeline` refuse une destination identique à la source et convertit les exceptions d'importeur en erreurs `ImportResult`. Des tests couvrent ces cas, mais ils n'ont pas été exécutés dans cette session.
- `NavigationRegion2D` et `NavigationAgent2D` raccordent le navmesh convexe 2D existant à l'arbre de scène. Un test couvre la navigation, le déplacement de région, l'activation de polygone et le rejet d'entrées invalides.
- `ImportPipeline::run_async` soumet l'import au `JobScheduler` partagé et retourne un future ; les tests couvrent le succès asynchrone et l'extension non prise en charge.
- Le pipeline persiste désormais les options et métadonnées d'import en JSON adjacent `.meximport`, avec installation via fichier temporaire et relecture dans le test.
- `JobScheduler::submit_cancellable` fournit une annulation coopérative via source/token atomiques, avec test d'un job annulé pendant qu'il attend dans la file.
- `AnimationTree` relie les transitions de `AnimationStateMachine` aux clips `AnimationPlayer`, y compris le chemin d'animation, les paramètres et le fondu ; un test cible le changement d'état et l'appel au lecteur.
- Job System renforcé : priorités avec vieillissement anti-famine, `JobFence` pour synchroniser des lots, file de retours réservée au thread principal, statistiques soumises/terminées/échouées, et allocations des blocs de contrôle suivies par `MemoryManager`.
- Raccordement Jobs/SceneTree : chaque arbre expose son scheduler runtime avec `get_job_scheduler()`, dépile les retours worker sur le thread propriétaire avant les callbacks de nœuds et arrête les workers avant de détruire les nœuds.
- Mémoire renforcée : `MemoryAllocator<T>` pour STL, stockage d'arène suivi et transférable, `PoolAllocator` fixe, aligné, thread-safe et avec validation des doubles libérations.
- `ResourceCache` et les files internes du scheduler allouent maintenant leurs nœuds/stockages via `MemoryManager`, pour relier le suivi mémoire aux ressources et aux jobs.
- Le scheduler rejette les attentes `wait_idle`/`JobFence::wait` depuis un worker lorsqu'elles pourraient bloquer le pool ; il sérialise aussi les appels à `shutdown` et termine les jobs déjà acceptés avant de joindre les workers.
- Aucun build ni test compilé n'a été lancé à la demande de l'utilisateur ; validation Visual Studio requise.
- Vulkan et Metal restent inchangés. Les autres éléments non terminés du cahier des charges restent à implémenter par lots.

## Lot interface/texte, physique/navigation et animation

- `scene/gui/TextEdit` multiligne ajouté et enregistré : texte/placeholder, rendu simple, caret, insertion/suppression, déplacements, Home/End. Les noms Home/End sont aussi reconnus par l'InputMap.
- `scene/gui/RichTextLabel` ajouté et enregistré : texte UTF-8, wrapping simple, lignes, balises couleur et retours `[br]`, append/clear et extraction plain text; test source BBCode/plain.
- CCD activable pour `RigidBody2D`; l'intégration balaye le mouvement via le test de déplacement, arrête le corps au contact et corrige sa vitesse normale. Une source de test couvre un corps rapide et un obstacle.
- `SpringJoint2D` connecte deux bodies du même espace au ressort du solveur physique fixe, avec anchors, repos, raideur, amortissement et nettoyage du RID. Un test source vérifie la force de rapprochement et les paramètres invalides.
- `AnimationPlayer` accepte désormais des pistes événementielles et appelle une méthode du nœud cible lorsque la lecture franchit une clé, y compris autour d'une boucle; une source de test couvre l'événement.
- Des sources de test supplémentaires couvrent les propriétés de `TextEdit`. Elles n'ont pas été exécutées ni compilées.
- Détails et limites : `docs/implementation-ui-physics-navigation-animation.md`. Les tests et la compilation restent réservés à Visual Studio, comme demandé.

## Lot animation, rendu/LOD, streaming et 3D

- Animation editor : ajout de création de clés événementielles à la méthode et de leur affichage dans la timeline.
- Rendu : `MeshInstance3D` sélectionne les meshes LOD selon la distance de la caméra active et utilise le matériau du niveau courant.
- Monde : `WorldRegion3D` charge/décharge une PackedScene par distance avec seuils d'entrée/sortie distincts.
- Physique : CCD également accessible depuis `RigidBody3D`.
- Navigation : `NavigationRegion3D`/`NavigationAgent3D` fournissent des chemins sur un plan local XZ transformé et une vitesse souhaitée au contrôleur.
- Tests sources ajoutés pour ces ajouts, sans compilation ni exécution. Détails, contraintes et limites : `docs/implementation-animation-render-world-3d.md`.

## Reprise demandée — Jobs, mémoire, physique 3D et animation

- Jobs : `JobTask` / `JobDependency` et soumission dépendante par continuations. Les tâches en attente ne bloquent pas les workers; une erreur d'allocation pendant l'inscription des callbacks est propagée au future et libère le compteur différé. Un test source couvre la chaîne et l'ordre d'exécution.
- Mémoire : le calcul de taille de l'allocateur central contrôle maintenant séparément le dépassement lié à l'alignement avant addition. Les métadonnées du PoolAllocator sont elles aussi suivies par MemoryManager. Des tests sources couvrent l'alignement irréalisable et la libération du suivi de métadonnées.
- Physique : ressorts 2D/3D, pivots 2D/3D, glissières 2D/3D et charnière 3D sont raccordés aux pas physiques. Les joints glissière contraignent le déplacement transversal et l'orientation tout en laissant le déplacement axial libre; la charnière maintient les ancres et aligne les axes tout en autorisant la rotation autour du pivot. Les nœuds de scène sont enregistrés. Les ressources polygonales convexes et concaves sont intégrées; validation géométrique, contacts SAT convexes, contacts sphère/boîte/capsule contre mesh concave, contact convex/concave, AABB et raycasts sont présents. Un BVH binaire construit à l'ajout de forme filtre les triangles candidats pour les contacts concaves et les raycasts de maillages. Le CCD 3D balaie désormais la translation et l'angle accumulé par sous-pas, puis applique une impulsion avec bras de levier au contact; une source couvre l'obstacle mince et la rotation rapide. Les maillages concaves restent statiques. Tests sources ajoutés, non exécutés.
- Animation : `AnimationBlendSpace1D/2D` sont exposés par `AnimationTree`; les pistes de propriétés sont mélangées par `AnimationPlayer`, et les poses de `Skeleton3D` par échantillonnage des clips. `SkeletonIK3D` fournit un solveur CCD paramétrable vers un nœud cible. L'arbre peut piloter un AnimationPlayer ou directement un squelette; lorsqu'il pilote le lecteur, il prend en charge son horloge et évite une double avance indépendante, y compris sans transition d'état à cette frame. `AnimationPlayer` extrait le delta d'une piste vectorielle de root motion, le pondère pour les blend spaces et retire cette piste de l'application de pose afin que le contrôleur physique puisse l'appliquer. Tests sources couvrent l'avancée de l'arbre, les blends, root motion pondéré et chaîne IK.
- Cycle de vie AnimationTree : les cibles AnimationPlayer/Skeleton3D sont résolues depuis ObjectDB par identifiant à chaque avance et réacquises après changement de chemin; un test source couvre la destruction du lecteur référencé.
- Éditeur AnimationTree : le dock permet de créer/supprimer des états, choisir l'état initial, gérer les transitions et configurer/supprimer les samples de blend spaces 1D/2D liés aux clips de l'AnimationPlayer; `state_machine_data` sérialise les données avec validation transactionnelle et tests sources. Le canvas spatial du graphe et le tracé visuel des blend spaces restent ouverts.
- Aucun compilateur ni exécuteur de test n'a été lancé pour cette reprise, selon la demande de laisser la compilation à Visual Studio. Ces changements doivent être compilés et testés dans Visual Studio avant intégration définitive.

Cette reprise ajoute `SliderJoint2D` au solveur itératif et au SceneTree, ainsi que `HingeJoint3D` au PhysicsServer, au SceneTree et au nettoyage des RIDs. Leurs tests sources vérifient translation axiale et rotation libre, contraintes latérales/angulaires, maintien des ancres et rejet d'entrées invalides. CMake inclut ces tests via la découverte des sources `tests/physics/*.cpp`.

La reprise suivante ajoute `SkeletonRetargeter3D`, enregistré dans les types de scène et traité à chaque frame. Il associe les os par nom avec table de remappage, transfère les deltas de pose par rapport aux repos des deux rigs et permet de pondérer les canaux position, rotation et échelle; `tests/animation/test_skeleton_retargeter_3d.cpp` couvre ces chemins au niveau source. Le dock Animation affiche désormais les états et transitions dans un canvas sélectionnable, et `AnimationStateMachine` conserve séparément son état initial afin que les transitions ne modifient pas la configuration sérialisée. Les tests sources couvrent la remise à zéro et le rechargement.

Ces ajouts ne clôturent pas l'ensemble des exigences de physique (CCD 3D par sous-pas avec résolution plafonnée, joints avancés, debug draw) ni d'animation (placement manuel persistant des nœuds et tracé visuel des blend spaces). Les sources des ajouts récents n'ont pas été compilées ni exécutées; elles doivent être vérifiées dans Visual Studio. Les quatre systèmes ne sont donc pas déclarés achevés tant que ces limites et cette validation restent ouvertes.


## Reprise — visibilité des outils et audit audio/monde/réseau (19 décembre 2026)

- Les neuf outils spécialisés de l'éditeur sont maintenant masqués au démarrage et accessibles depuis `Affichage > Panneaux spécialisés`. Ils ne sont plus intégrés à la disposition initiale.
- Un audit détaillé de l'archive et des limites restantes est disponible dans `docs/audit-integration-2026-12-19.md`.
- Important : les lecteurs audio, décodeurs WAV/Ogg/MP3, effets, bus, lecteurs 2D/3D, particules CPU, terrain/chunks/LOD, WorldStreamer et primitives TCP/UDP/HTTP/WebSocket existaient déjà dans la base fournie. Ils n'ont pas été dupliqués.
- Les extensions qui restent réellement nécessaires sont identifiées dans l'audit : streaming audio progressif, ressource de layout des bus, zones de réverbération, compute GPU réel, streaming monde asynchrone sûr, terrain monde ouvert, TLS/RPC/réplication, et connexions restantes des panneaux Animation/Material/Debugger.
- Validation : inspection des sources et du diff uniquement. Aucun build Visual Studio/MSVC ni test interactif complet n'a été exécuté.
