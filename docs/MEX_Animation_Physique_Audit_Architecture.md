# MEX Engine — Audit et architecture cible des moteurs d’animation et de physique

**Date de l’audit :** 31 décembre 2026  
**Dépôt :** `metoushael/MEX-Engine`  
**Branche examinée :** `modif`  
**Périmètre exclusif :** moteur d’animation, moteur physique et leurs outils d’édition.  
**Hors périmètre de cette phase :** moteur de rendu. Les interfaces proposées devront réutiliser le viewport et les services de rendu déjà présents, sans entreprendre une refonte du renderer.

> Ce document est un inventaire d’architecture et de fichiers à créer/compléter, pas une déclaration que tous ces fichiers existent déjà ou que les fonctionnalités sont déjà implémentées. Les fichiers existants doivent être étendus plutôt que remplacés aveuglément.

---

## 1. Résumé de l’audit GitHub

L’arbre de la branche `modif` contient déjà des fondations importantes. MEX ne part donc pas de zéro.

### 1.1 Animation — éléments déjà présents

| Élément existant | Fichiers repérés | État / rôle |
|---|---|---|
| Lecture et contrôle des animations | `scene/animation/animation_player.h/.cpp` | Présent : lecture, pistes et événements/method tracks. |
| Arbre d’animation | `scene/animation/animation_tree.h/.cpp` | Présent : raccordement des états et des lecteurs. |
| Machine à états | `scene/animation/animation_state_machine.h/.cpp` | Présent : états, transitions et Blend Spaces 1D/2D intégrés dans ces fichiers. |
| Squelette 3D | `scene/3d/skeleton_3d.h/.cpp` | Présent : os, hiérarchie, poses et animations importées. |
| IK | `scene/3d/skeleton_ik_3d.h/.cpp` | Présent : solveur IK existant, à évaluer et enrichir. |
| Retargeting | `scene/3d/skeleton_retargeter_3d.h/.cpp` | Présent : base de retargeting, à compléter pour les profils et cas complexes. |
| Dock Animation | `editor/editor_animation.cpp` | Présent : édition de clips/arbres et aperçu du vrai Skeleton3D dans le viewport. |
| Tests animation | `tests/animation/` | Plusieurs tests existent pour player, blend, root motion, state machine, IK et retargeting. |

Le rapport `docs/ANIMATION_EDITOR_AUDIT_2026-12-19.md` précise que l’ancien graphe de démonstration factice a été retiré. Le dock actuel pilote les objets réels de la scène. Il ne faut donc pas recréer un faux graphe : il faut construire un véritable éditeur relié aux données runtime.

### 1.2 Physique — éléments déjà présents

| Élément existant | Fichiers repérés | État / rôle |
|---|---|---|
| Serveur physique 3D | `servers/physics_server_3d.h/.cpp` | Présent : espace, corps, formes, contacts et simulation. Audit interne détaillé à poursuivre. |
| Serveur physique 2D | `servers/physics_server_2d.h/.cpp` | Présent. |
| Corps et zones 3D | `scene/3d/physics_body_3d.h/.cpp` | Présent : StaticBody3D, RigidBody3D, CharacterBody3D et Area3D sont documentés dans le guide. |
| Formes de collision 3D | `scene/3d/collision_shape_3d.h/.cpp` | Présent. |
| Matériau physique | `scene/physics/physics_material.h` | Présent. |
| Joints | `scene/physics/joints/{pin,slider,spring}_joint_2d.*`, `scene/physics/joints/{pin,slider,spring,hinge}_joint_3d.*` | Présents : pivots, glissières, ressorts 2D/3D et charnière 3D. |
| CCD | `tests/physics/test_physics_2d_ccd.cpp`, `test_physics_3d_ccd.cpp` | Tests sources présents. La documentation décrit un balayage par sous-pas, pas un calcul analytique exact du temps d’impact. |
| Maillages de collision | tests `test_convex_shape_3d.cpp`, `test_concave_mesh_3d.cpp` | Des chemins convexes/concaves sont présents et testés par sources. |
| Interface physique éditeur | `editor/physics/editor_physics.h/.cpp` | Présente, mais très légère : l’en-tête visible ne déclare qu’un état d’impulsion et une fonction de dessin. Ce n’est pas encore un Physics Debugger professionnel. |
| Guide | `docs/physics-3d-guide.md` | Présent : architecture et limites actuelles documentées. |

**Attention :** la présence de classes, de tests sources ou de noms de fichiers ne prouve pas la stabilité d’un solveur de production. Il faut mesurer la stabilité, la précision, les performances et les cas limites.

---

## 2. Architecture cible — moteur d’animation

Objectif : un système de production de contenu 3D, inspiré des capacités d’Unreal Engine et des outils de rigging/animation de Blender, mais construit dans l’architecture MEX. Cela ne signifie pas une parité automatique avec ces logiciels.

### 2.1 Runtime : fichiers à conserver et à faire évoluer

Ne pas dupliquer ces fichiers. Les compléter en gardant les API publiques compatibles autant que possible :

```text
scene/animation/
  animation_player.h
  animation_player.cpp
  animation_tree.h
  animation_tree.cpp
  animation_state_machine.h
  animation_state_machine.cpp

scene/3d/
  skeleton_3d.h
  skeleton_3d.cpp
  skeleton_ik_3d.h
  skeleton_ik_3d.cpp
  skeleton_retargeter_3d.h
  skeleton_retargeter_3d.cpp
```

### 2.2 Runtime : nouveaux fichiers recommandés

```text
scene/animation/
  animation_clip.h
  animation_clip.cpp
  animation_curve.h
  animation_curve.cpp
  animation_track.h
  animation_track.cpp
  animation_track_transform.h
  animation_track_transform.cpp
  animation_track_property.h
  animation_track_property.cpp
  animation_track_audio.h
  animation_track_audio.cpp
  animation_track_event.h
  animation_track_event.cpp
  animation_node.h
  animation_node.cpp
  animation_node_clip.h
  animation_node_clip.cpp
  animation_node_blend2.h
  animation_node_blend2.cpp
  animation_node_blend3.h
  animation_node_blend3.cpp
  animation_node_add2.h
  animation_node_add2.cpp
  animation_node_transition.h
  animation_node_transition.cpp
  animation_node_state_machine.h
  animation_node_state_machine.cpp
  animation_blend_space_1d.h
  animation_blend_space_1d.cpp
  animation_blend_space_2d.h
  animation_blend_space_2d.cpp
  animation_layer.h
  animation_layer.cpp
  animation_sync_group.h
  animation_sync_group.cpp
  animation_pose.h
  animation_pose.cpp
  animation_pose_cache.h
  animation_pose_cache.cpp
  animation_mixer.h
  animation_mixer.cpp
  animation_compression.h
  animation_compression.cpp
  animation_database.h
  animation_database.cpp
  motion_matching.h
  motion_matching.cpp
  root_motion.h
  root_motion.cpp
  animation_constraint.h
  animation_constraint.cpp
  animation_spring_bone.h
  animation_spring_bone.cpp
  animation_facial.h
  animation_facial.cpp
  animation_morph_track.h
  animation_morph_track.cpp

scene/3d/
  skeleton_profile.h
  skeleton_profile.cpp
  skeleton_bone_metadata.h
  skeleton_bone_metadata.cpp
  skeleton_modifier_3d.h
  skeleton_modifier_3d.cpp
  skeleton_ik_fabrik_3d.h
  skeleton_ik_fabrik_3d.cpp
  skeleton_ik_two_bone_3d.h
  skeleton_ik_two_bone_3d.cpp
  skeleton_look_at_modifier_3d.h
  skeleton_look_at_modifier_3d.cpp
  skeleton_physical_bones_3d.h
  skeleton_physical_bones_3d.cpp
  skin_binding_3d.h
  skin_binding_3d.cpp
  mesh_skin_weights.h
  mesh_skin_weights.cpp
```

Ces noms constituent une proposition de découpage. Avant création, vérifier si une classe équivalente existe déjà sous un autre nom ou dans un fichier regroupé. En particulier, les Blend Spaces et les method tracks sont déjà signalés comme intégrés à d’autres fichiers dans l’audit du dépôt : ne pas créer de doublons sans migration explicite.

### 2.3 Fonctions runtime attendues

- Évaluation des poses locales et globales, hiérarchie d’os, propagation parent-enfant et mise à jour efficace des matrices.
- Mélange multi-clips, couches additives/override, masques par os, poids, priorités, sync groups et transitions conditionnelles.
- Blend Space 1D/2D avec triangulation/interpolation stable, et possibilité d’étendre vers des espaces multidimensionnels.
- Courbes d’animation, pistes transform/property/event/audio, événements fiables en lecture normale, inversée et en boucle.
- Root motion extrait, accumulé et remis au contrôleur physique sans double déplacement.
- IK CCD améliorée, FABRIK, Two-Bone IK, look-at, contraintes d’os, limites articulaires et solve order explicite.
- Retargeting avec profils source/cible, correspondance des os, axes, proportions, pose de référence et correction de proportions.
- Animation faciale : blend shapes/morph targets, courbes faciales et synchronisation audio/visèmes.
- Motion matching : base de poses, caractéristiques, recherche, inertialisation et transitions. À introduire après la fiabilisation du pipeline de pose.
- Compression d’animation, réduction d’échantillons, quantification, streaming des données et cache de poses.
- Évaluation parallèle via le Job System, avec synchronisation claire et aucune mutation non protégée du SceneTree depuis les workers.

### 2.4 Rigging et édition de squelette — expérience Blender-like

Le modèle doit être visible dans le viewport 3D existant. L’éditeur doit manipuler les données réelles du modèle, pas un mannequin ou cube de substitution.

```text
editor/animation/
  animation_editor_panel.h
  animation_editor_panel.cpp
  animation_timeline.h
  animation_timeline.cpp
  animation_dopesheet.h
  animation_dopesheet.cpp
  animation_curve_editor.h
  animation_curve_editor.cpp
  animation_graph_editor.h
  animation_graph_editor.cpp
  animation_graph_node.h
  animation_graph_node.cpp
  animation_graph_connection.h
  animation_graph_connection.cpp
  animation_blend_space_editor.h
  animation_blend_space_editor.cpp
  animation_preview_scene.h
  animation_preview_scene.cpp
  animation_preview_controller.h
  animation_preview_controller.cpp
  skeleton_editor_panel.h
  skeleton_editor_panel.cpp
  skeleton_tree_view.h
  skeleton_tree_view.cpp
  skeleton_bone_gizmo.h
  skeleton_bone_gizmo.cpp
  skeleton_edit_tool.h
  skeleton_edit_tool.cpp
  rigging_tool.h
  rigging_tool.cpp
  skin_weight_painter.h
  skin_weight_painter.cpp
  skin_binding_editor.h
  skin_binding_editor.cpp
  retarget_profile_editor.h
  retarget_profile_editor.cpp
  ik_goal_editor.h
  ik_goal_editor.cpp
  animation_debugger_panel.h
  animation_debugger_panel.cpp
```

**Fonctions de l’interface :**

1. Charger/sélectionner un personnage 3D avec son mesh, son squelette et ses clips.
2. Afficher le squelette en overlay dans le viewport : os, noms, axes, parentage, chaînes IK et contrôleurs.
3. Sélectionner, déplacer, tourner et redimensionner les contrôleurs/os avec gizmos et modes locaux/globaux.
4. Créer/renommer/supprimer des os dans un mode d’édition contrôlé, modifier les parents et recalculer les transforms de référence.
5. Créer des chaînes IK, placer des effecteurs/targets, régler les contraintes et prévisualiser le résultat.
6. Afficher/éditer les poids de skinning sur le mesh avec pinceau, influence, normalisation, miroir et visualisation des influences.
7. Créer et sauvegarder des profils de retargeting, associer les os et comparer les poses.
8. Timeline avec lecture, pause, arrêt, boucle, vitesse, scrubbing, marqueurs et clés.
9. Dope Sheet pour déplacer/copier/coller les clés, filtrer les pistes, éditer les événements et grouper les canaux.
10. Éditeur de courbes avec tangentes, interpolation, handles, zoom et sélection multiple.
11. Graphe d’animation réel : nœuds typés, ports, connexions, validation, zoom, pan, sélection multiple, copier/coller, undo/redo, paramètres, transitions et sauvegarde/restauration de la disposition.
12. Preview isolée : scène temporaire, caméra/lumières dédiées, fond, comparaison de clips et restauration sûre de l’état initial.
13. Inspecteur des propriétés de clip, os, contrôleur IK, piste, nœud de graphe et profil.
14. Diagnostic en direct : pose courante, temps d’évaluation, nombre d’os, transitions actives, poids de blend et avertissements.

**Important :** l’éditeur de poids de skinning et l’édition de rig nécessitent que le pipeline d’import fournisse les données de mesh, influences, indices d’os et bind poses. Un simple `Skeleton3D` ne suffit pas à produire un outil complet de rigging.

---

## 3. Architecture cible — moteur physique avancé

Objectif : un moteur physique 2D/3D robuste et extensible, capable de servir des jeux exigeants. Le niveau « très avancé » doit être atteint par des systèmes réellement implémentés et validés, pas par une longue liste de classes vides.

### 3.1 Runtime existant à conserver et auditer

```text
servers/
  physics_server_2d.h
  physics_server_2d.cpp
  physics_server_3d.h
  physics_server_3d.cpp

scene/3d/
  physics_body_3d.h
  physics_body_3d.cpp
  collision_shape_3d.h
  collision_shape_3d.cpp

scene/physics/
  physics_material.h
  joints/
    pin_joint_2d.h/.cpp
    slider_joint_2d.h/.cpp
    spring_joint_2d.h/.cpp
    pin_joint_3d.h/.cpp
    slider_joint_3d.h/.cpp
    spring_joint_3d.h/.cpp
    hinge_joint_3d.h/.cpp
```

### 3.2 Nouveaux modules runtime recommandés

```text
servers/physics/
  physics_space_3d.h
  physics_space_3d.cpp
  physics_body_3d_internal.h
  physics_body_3d_internal.cpp
  physics_broad_phase_3d.h
  physics_broad_phase_3d.cpp
  physics_dynamic_tree_3d.h
  physics_dynamic_tree_3d.cpp
  physics_narrow_phase_3d.h
  physics_narrow_phase_3d.cpp
  physics_contact_manifold_3d.h
  physics_contact_manifold_3d.cpp
  physics_contact_cache_3d.h
  physics_contact_cache_3d.cpp
  physics_constraint_solver_3d.h
  physics_constraint_solver_3d.cpp
  physics_island_manager_3d.h
  physics_island_manager_3d.cpp
  physics_sleep_manager_3d.h
  physics_sleep_manager_3d.cpp
  physics_ccd_3d.h
  physics_ccd_3d.cpp
  physics_query_3d.h
  physics_query_3d.cpp
  physics_character_controller_3d.h
  physics_character_controller_3d.cpp
  physics_vehicle_3d.h
  physics_vehicle_3d.cpp
  physics_wheel_3d.h
  physics_wheel_3d.cpp
  physics_tire_model_3d.h
  physics_tire_model_3d.cpp
  physics_soft_body_3d.h
  physics_soft_body_3d.cpp
  physics_cloth_3d.h
  physics_cloth_3d.cpp
  physics_rope_3d.h
  physics_rope_3d.cpp
  physics_fluid_3d.h
  physics_fluid_3d.cpp
  physics_destruction_3d.h
  physics_destruction_3d.cpp
  physics_fracture_3d.h
  physics_fracture_3d.cpp
  physics_scene_query_3d.h
  physics_scene_query_3d.cpp
  physics_debug_draw_3d.h
  physics_debug_draw_3d.cpp
  physics_profiler_3d.h
  physics_profiler_3d.cpp

scene/physics/
  physics_material_3d.h
  physics_material_3d.cpp
  physics_layer_3d.h
  physics_layer_3d.cpp
  joints/
    cone_twist_joint_3d.h
    cone_twist_joint_3d.cpp
    six_dof_joint_3d.h
    six_dof_joint_3d.cpp
    fixed_joint_3d.h
    fixed_joint_3d.cpp
    gear_joint_3d.h
    gear_joint_3d.cpp
    pulley_joint_3d.h
    pulley_joint_3d.cpp
    articulation_joint_3d.h
    articulation_joint_3d.cpp

scene/3d/
  vehicle_body_3d.h
  vehicle_body_3d.cpp
  soft_body_3d.h
  soft_body_3d.cpp
  cloth_body_3d.h
  cloth_body_3d.cpp
  rope_3d.h
  rope_3d.cpp
  physical_bone_3d.h
  physical_bone_3d.cpp
```

Cette liste est une cible de découpage logique. Certains sous-systèmes peuvent rester internes à `PhysicsServer3D` si cela correspond mieux au code actuel. Ne pas imposer une explosion de fichiers sans bénéfice architectural.

### 3.3 Capacités physiques à viser

**Simulation rigide et collisions**
- Broad phase avec arbre dynamique AABB, filtrage par couches/masques et mise à jour incrémentale.
- Narrow phase robuste : sphère, boîte, capsule, convexes, concaves/triangles, contacts persistants et manifolds.
- GJK/EPA ou algorithme équivalent documenté pour les convexes ; SAT adapté aux formes appropriées.
- Détection continue des collisions (CCD) avec calcul fiable du temps d’impact ou méthode conservative advancement ; documenter précisément les limites.
- Solveur séquentiel itératif avec warm starting, friction statique/dynamique, restitution, correction de pénétration, contraintes et sous-pas.
- Gestion des îlots, sommeil/réveil, stabilité numérique, grande échelle de masse et déterminisme configurable.
- Raycast, shape cast, overlap, sweep, callbacks de contacts et requêtes filtrées.
- Matériaux physiques combinés : friction, restitution, anisotropie et règles de combinaison configurables.

**Contraintes et articulations**
- Fixed, hinge, slider, spring, cone-twist, 6DOF, gear et pulley.
- Limites, moteurs, amortissement, raideur, force/couple maximal, break force et break torque.
- Chaînes articulées et articulations physiques pour ragdolls.
- Stabilisation, limites angulaires, gestion des masses et tests de longue durée.

**Personnages et véhicules**
- Contrôleur de personnage avec déplacement balayé, pentes, marches, glissade, plateformes mobiles, sol/wall/ceiling et gestion de l’accélération.
- Véhicules avec suspension, roues, friction longitudinale/latérale, freinage, direction, différentiel et paramètres de pneus.
- Intégration du root motion avec le contrôleur sans téléportation ni double application du mouvement.

**Simulation avancée**
- Soft bodies, cloth, ropes et tissus via solveur adapté (PBD/XPBD ou autre) et budget de simulation configurable.
- Destruction/fracture avec séparation en fragments, contraintes cassables et limites de coût.
- Physique de personnages articulés et ragdolls, y compris passage animation ↔ physique (physical animation).
- Fluides seulement comme module séparé et optionnel : ne pas mélanger prématurément ce chantier au noyau rigide.

### 3.4 Physics Debugger et outils éditeur

```text
editor/physics/
  physics_debugger_panel.h
  physics_debugger_panel.cpp
  physics_debug_draw_viewport.h
  physics_debug_draw_viewport.cpp
  physics_body_inspector.h
  physics_body_inspector.cpp
  physics_shape_editor.h
  physics_shape_editor.cpp
  physics_joint_editor.h
  physics_joint_editor.cpp
  physics_material_editor.h
  physics_material_editor.cpp
  physics_simulation_controller.h
  physics_simulation_controller.cpp
  physics_profiler_panel.h
  physics_profiler_panel.cpp
  physics_collision_matrix.h
  physics_collision_matrix.cpp
  physics_vehicle_editor.h
  physics_vehicle_editor.cpp
  physics_ragdoll_editor.h
  physics_ragdoll_editor.cpp
```

Le Physics Debugger doit afficher dans le viewport : formes de collision, AABB, axes, normales, points de contact, manifolds, vitesses, centres de masse, joints/ancres, limites, îlots, CCD sweeps, raycasts et zones. Il doit proposer filtres par type/couche, pause, pas unique, lecture, reprise, inspection d’un corps et statistiques.

La simulation éditeur doit fonctionner dans un monde de prévisualisation isolé ou avec snapshots/restauration sûrs. Elle ne doit pas modifier irréversiblement la scène de travail.

---

## 4. Intégration entre animation et physique

Les deux moteurs doivent partager des contrats explicites :

1. `AnimationPlayer`/`AnimationTree` produisent une pose évaluée.
2. Le système de squelette applique les poses et contraintes.
3. Le système de physical bones peut prendre le contrôle de certaines articulations.
4. Le contrôleur de personnage consomme le root motion, le combine avec les forces et collisions, puis renvoie le transform réellement accepté.
5. Les transitions animation ↔ ragdoll doivent être progressives et configurables.
6. Les jobs d’animation et de physique doivent respecter des phases de frame fixes et des barrières de synchronisation.
7. Aucun accès concurrent non protégé aux nœuds de scène ou aux ressources éditées.

Fichiers de liaison proposés :

```text
scene/animation/
  animation_physics_bridge.h
  animation_physics_bridge.cpp
  physical_animation_controller.h
  physical_animation_controller.cpp

scene/3d/
  physical_skeleton_3d.h
  physical_skeleton_3d.cpp
```

---

## 5. Tests, benchmarks et validation indispensables

```text
tests/animation/
  test_animation_curve.cpp
  test_animation_layers.cpp
  test_animation_graph_serialization.cpp
  test_animation_blend_space_2d.cpp
  test_animation_compression.cpp
  test_animation_motion_matching.cpp
  test_animation_fabrik.cpp
  test_animation_two_bone_ik.cpp
  test_animation_skinning.cpp
  test_animation_retarget_profiles.cpp
  test_animation_preview_restore.cpp
  test_animation_physics_bridge.cpp

tests/physics/
  test_physics_broad_phase_3d.cpp
  test_physics_narrow_phase_3d.cpp
  test_physics_contact_manifold_3d.cpp
  test_physics_solver_stability_3d.cpp
  test_physics_warm_start_3d.cpp
  test_physics_sleep_islands_3d.cpp
  test_physics_ccd_toi_3d.cpp
  test_physics_shape_cast_3d.cpp
  test_physics_joint_limits_3d.cpp
  test_physics_joint_breaking_3d.cpp
  test_physics_character_controller_3d.cpp
  test_physics_vehicle_3d.cpp
  test_physics_ragdoll_3d.cpp
  test_physics_soft_body_3d.cpp
  test_physics_cloth_3d.cpp
  test_physics_determinism_3d.cpp
  test_physics_stress_1000_bodies.cpp

benchmarks/
  benchmark_animation_pose_evaluation.cpp
  benchmark_animation_blending.cpp
  benchmark_animation_skinning.cpp
  benchmark_physics_broad_phase.cpp
  benchmark_physics_solver.cpp
  benchmark_physics_many_bodies.cpp
```

Chaque nouveau système doit avoir :
- tests unitaires sur les cas normaux et invalides ;
- tests d’intégration SceneTree/Editor ;
- tests de stabilité et de régression ;
- benchmarks reproductibles ;
- métriques de temps CPU, allocations, mémoire, nombre de contacts et jobs ;
- vérification MSVC/C++23 sur l’environnement Windows cible.

Ne pas annoncer « niveau Unreal » avant d’avoir des résultats de validation et des scènes de démonstration comparables.

---

## 6. Ordre d’implémentation recommandé

### Phase A — consolider l’existant
1. Lire intégralement `PhysicsServer3D`, `Skeleton3D`, `AnimationPlayer`, `AnimationTree`, IK, retargeter et leurs appels depuis SceneTree.
2. Documenter précisément les invariants, ownership, handles/RID, ordre de frame et sérialisation.
3. Ajouter les tests manquants avant de refactoriser.
4. Corriger les problèmes de stabilité et de cohérence d’API sans casser les scènes existantes.

### Phase B — animation de production
1. `AnimationPose`, `AnimationMixer`, courbes et pistes typées.
2. Layers, masques, sync groups, Blend Spaces robustes.
3. IK FABRIK/Two-Bone, contraintes et retargeting par profils.
4. Graphe complet avec ports, navigation, sérialisation, undo/redo.
5. Timeline/Dope Sheet/Curve Editor.
6. Rigging, édition de squelette, skin weights et preview isolée.
7. Compression, cache, motion matching et animation faciale.
8. Profiler et tests de performance.

### Phase C — physique de production
1. Auditer broad phase/narrow phase/contacts/solveur déjà présents.
2. Stabiliser manifolds, warm starting, îlots, sommeil et CCD.
3. Compléter les joints et leurs limites/moteurs/ruptures.
4. Character Controller avancé et requêtes spatiales.
5. Véhicules et suspension.
6. Ragdoll et physical animation.
7. Soft body/cloth/rope et destruction, après stabilisation du noyau.
8. Physics Debugger, simulation éditeur et profiler.

### Phase D — intégration croisée
1. Root motion + contrôleur.
2. Ragdoll ↔ animation.
3. Animation physique des personnages.
4. Synchronisation Job System/frame fixe.
5. Scènes de démonstration complètes et benchmarks.

Le renderer n’est pas le chantier de cette phase. Le viewport existant est consommé comme surface de visualisation pour le rigging, les previews et le debugger.

---

## 7. Règles de modification du dépôt

- Travailler sur `modif`, pas sur `main`.
- Ne pas supprimer/remplacer les systèmes existants sans audit de leurs usages.
- Ne pas créer des fichiers vides uniquement pour remplir l’arborescence.
- Ne pas déclarer une fonctionnalité terminée sur la seule présence d’une classe.
- Ajouter les sources au système CMake existant si nécessaire. Le projet utilise actuellement `GLOB_RECURSE` pour les sources `scene`, `servers`, `modules` et `editor`, avec `CONFIGURE_DEPENDS`.
- Préserver les tests existants et ajouter les nouveaux dans le mécanisme de test approprié.
- Ne pas commencer la refonte du moteur de rendu dans ce lot.
- Faire des commits séparés par sous-système : animation runtime, animation editor, physique runtime, physics debugger, intégration et tests.

---

## 8. Références du dépôt examinées

- `IMPLEMENTATION_STATUS.md`
- `docs/ANIMATION_EDITOR_AUDIT_2026-12-19.md`
- `docs/physics-3d-guide.md`
- `scene/animation/animation_player.h/.cpp`
- `scene/animation/animation_tree.h/.cpp`
- `scene/animation/animation_state_machine.h/.cpp`
- `scene/3d/skeleton_3d.h/.cpp`
- `scene/3d/skeleton_ik_3d.h/.cpp`
- `scene/3d/skeleton_retargeter_3d.h/.cpp`
- `servers/physics_server_3d.h/.cpp`
- `scene/3d/physics_body_3d.h/.cpp`
- `scene/3d/collision_shape_3d.h/.cpp`
- `scene/physics/joints/`
- `editor/editor_animation.cpp`
- `editor/physics/editor_physics.h/.cpp`
- `tests/animation/`
- `tests/physics/`
- `CMakeLists.txt`

Dépôt : https://github.com/metoushael/MEX-Engine/tree/modif

---

## 9. Conclusion

MEX possède déjà un socle d’animation et de physique non négligeable. Le travail principal n’est pas de remplacer tout ce qui existe, mais de transformer ces fondations en systèmes complets, testables, intégrés et utilisables dans l’éditeur.

La priorité immédiate est donc :
1. consolider le runtime animation et créer un véritable espace de travail rigging/animation ;
2. consolider le solveur physique 3D et fournir un Physics Debugger complet ;
3. relier proprement animation, root motion, contrôleurs et ragdolls ;
4. reporter le moteur de rendu à une phase ultérieure.
