# MEX — Bilan animation et physique

## Périmètre et méthode

Base utilisée : archive fournie MEX-Engine-main.zip. Le document d’architecture fourni est conservé dans docs. Les modifications ont été réalisées dans une copie de cette archive. Aucun dépôt distant n’a été modifié.

Aucune compilation, exécution de tests ou mesure de performance n’a été effectuée, conformément à la demande. Les tests sont livrés sous forme de sources. L’examen des fichiers et les contrôles d’intégrité des archives ne valident pas la compilation ni le comportement à l’exécution.

## Couverture de l’animation

- Poses locales, propagation hiérarchique, capture et application de poses, mélange de couches avec masques et mode additif.
- Courbes de Hermite, intégration aux pistes du lecteur et édition des tangentes dans le panneau de clés.
- IK CCD, FABRIK et deux os dans le solveur existant, cible de pôle pour deux os.
- Correspondances de retargeting sérialisables et option de mise à l’échelle des translations.
- Extraction et consommation du root motion, liaison au déplacement physique du personnage.
- Recherche de poses par caractéristiques, horloge de synchronisation et quantification de séquences de poses sous forme de classes utilisables.
- Contrôleur d’animation physique avec forces de rappel et pondération des poses physiques.
- Graphe d’états éditable et disposition persistante dans AnimationTree. Aperçu et édition de poses sur le squelette de scène.

## Couverture de la physique

- Recherche de paires AABB par tri sur un axe et intégration au serveur 3D.
- Cache des impulsions de contact et réutilisation pour le solveur itératif.
- Limites et moteur de charnière 3D, avec propriétés exposées au nœud de joint.
- Solveur XPBD de particules et nœud déformable pour corde, tissu ou réseau volumique de distances. Simulation locale avec sol plan facultatif et affichage des contraintes.
- Statistiques par espace, réglages de couches et de masques, commandes pour corps, charnières, déformables et animation physique dans le panneau éditeur.

## Limites par rapport à la cible

La cible complète du document n’est pas atteinte. Les éléments suivants demandent encore du travail ou une validation dédiée.

- Animation : pistes audio et faciales/visèmes intégrées, profils de rig complets avec correction des axes, contraintes de rotation et ordre de modificateurs, inertialisation de motion matching, cache et streaming intégrés, évaluation parallèle synchronisée.
- Éditeur animation : graphe général à ports typés, historique undo/redo complet, dope sheet avancée avec presse-papiers et sélection multiple, édition directe des handles de courbe, rigging et peinture de poids sur mesh, scène de prévisualisation isolée et comparaison de clips.
- Physique : arbre AABB dynamique incrémental, validation approfondie des contacts et du solveur, îlots et sommeil coordonnés, CCD avec temps d’impact fiable, requêtes de forme générales, matériaux anisotropes, articulations supplémentaires et rupture, véhicules et pneus, destruction, fluides optionnels.
- Déformables : le solveur de distances ne fournit pas encore de maillage rendu, de collisions générales avec les corps rigides ni de contraintes volumétriques complètes.
- Éditeur physique : affichage exhaustif des contacts, axes, îlots et balayages, commande pas à pas et monde de prévisualisation isolé restent à compléter.
- Validation : les tests sources couvrent plusieurs fonctions ajoutées, mais la couverture de chaque fichier et les scénarios d’intégration éditeur ne sont pas exhaustifs. Les benchmarks fournis mesurent des charges ciblées, sans résultats mesurés. Le benchmark de corps rigides sans formes ne représente pas une scène de collisions dense.

## Organisation des livrables

L’archive complète contient le projet et ses dépendances présentes dans la base. Les archives animation, physique et éditeur regroupent les sources pertinentes pour consultation ou intégration. Elles dépendent du projet complet et ne sont pas des projets autonomes. Certains fichiers partagés figurent dans plusieurs archives.

Les benchmarks sont facultatifs dans CMake et désactivés par défaut. Aucun binaire n’a été produit.

## Inventaire des changements

Ajouts : 35. Fichiers modifiés : 22. Fichiers de la base absents : 0.

### Ajouts

- `benchmarks/benchmark_animation_blending.cpp`
- `benchmarks/benchmark_animation_pose_evaluation.cpp`
- `benchmarks/benchmark_common.h`
- `benchmarks/benchmark_physics_broad_phase.cpp`
- `benchmarks/benchmark_physics_many_bodies.cpp`
- `benchmarks/benchmark_physics_solver.cpp`
- `docs/MEX_Animation_Physique_Audit_Architecture.md`
- `scene/3d/deformable_body_3d.cpp`
- `scene/3d/deformable_body_3d.h`
- `scene/animation/animation_compression.cpp`
- `scene/animation/animation_compression.h`
- `scene/animation/animation_curve.cpp`
- `scene/animation/animation_curve.h`
- `scene/animation/animation_physics_bridge.cpp`
- `scene/animation/animation_physics_bridge.h`
- `scene/animation/animation_pose.cpp`
- `scene/animation/animation_pose.h`
- `scene/animation/motion_matching.cpp`
- `scene/animation/motion_matching.h`
- `scene/animation/physical_animation_controller.cpp`
- `scene/animation/physical_animation_controller.h`
- `servers/physics/physics_broad_phase_3d.cpp`
- `servers/physics/physics_broad_phase_3d.h`
- `servers/physics/physics_particle_solver_3d.cpp`
- `servers/physics/physics_particle_solver_3d.h`
- `tests/animation/test_animation_compression.cpp`
- `tests/animation/test_animation_controller_settings.cpp`
- `tests/animation/test_animation_curve.cpp`
- `tests/animation/test_animation_layers.cpp`
- `tests/animation/test_animation_motion_matching.cpp`
- `tests/animation/test_animation_track_curve.cpp`
- `tests/physics/test_physics_broad_phase_3d.cpp`
- `tests/physics/test_physics_determinism_3d.cpp`
- `tests/physics/test_physics_particle_solver_3d.cpp`
- `tests/physics/test_physics_space_stats_3d.cpp`

### Modifications

- `CMakeLists.txt`
- `editor/editor_animation.cpp`
- `editor/physics/editor_physics.cpp`
- `scene/3d/physics_body_3d.cpp`
- `scene/3d/physics_body_3d.h`
- `scene/3d/skeleton_3d.cpp`
- `scene/3d/skeleton_3d.h`
- `scene/3d/skeleton_ik_3d.cpp`
- `scene/3d/skeleton_ik_3d.h`
- `scene/3d/skeleton_retargeter_3d.cpp`
- `scene/3d/skeleton_retargeter_3d.h`
- `scene/animation/animation_player.cpp`
- `scene/animation/animation_player.h`
- `scene/animation/animation_tree.cpp`
- `scene/animation/animation_tree.h`
- `scene/physics/joints/hinge_joint_3d.cpp`
- `scene/physics/joints/hinge_joint_3d.h`
- `scene/register_scene_types.cpp`
- `servers/physics_server_3d.cpp`
- `servers/physics_server_3d.h`
- `tests/animation/test_skeleton_ik_3d.cpp`
- `tests/physics/test_hinge_joint_3d.cpp`

### Absents de la copie

Aucun.

