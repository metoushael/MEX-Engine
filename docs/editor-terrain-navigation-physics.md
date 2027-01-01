# Outils d'édition Terrain, Navigation et Physique

## Accès
Ouvrir **Affichage > Panneaux spécialisés**. Les panneaux sont masqués par défaut et agissent sur le nœud actuellement sélectionné dans l'arbre de scène.

## Terrain 3D
Le panneau `Terrain 3D` cible `Terrain3D::get_terrain_data()`.
- Informations : dimensions de `TerrainData` et nombre de chunks générés.
- Chunks : modification de `chunk_size` et appel de `regenerate()`.
- Relief procédural : `generate_noise(seed, amplitude, frequency)`.
- Sculpture : sélection d'un centre X/Z, rayon et intensité ; la brosse applique un falloff radial et appelle `set_height()` sur les échantillons couverts, puis `regenerate()`.

La sculpture actuelle est un outil numérique par coordonnées, pas encore une peinture au pinceau directement sur la surface du viewport. Le terrain ne dispose pas encore d'une collision dédiée synchronisée automatiquement, d'un système de couches de matériaux/splat maps, d'un streaming asynchrone ou d'un undo/redo spécialisé.

## Navigation 3D
Sur `NavigationRegion3D`, le panneau peut créer un polygone rectangulaire sur le plan local XZ, l'activer ou le supprimer. Les identifiants doivent être uniques dans la région. La création de polygones est une aide manuelle : elle ne constitue pas un générateur de NavMesh depuis les meshes ou les collisions.

Sur `NavigationAgent3D`, le panneau définit la cible et la vitesse et expose les résultats du calcul de chemin. Le contrôleur du personnage reste responsable d'appliquer `get_desired_velocity()` à son corps et d'appeler le mouvement physique.

Limitations runtime existantes : navigation 3D plane XZ, pas de baking automatique, pas de RVO/évitement multi-agents, pas d'obstacles dynamiques ni de liens spéciaux.

## Physique 3D
Sur `RigidBody3D`, le panneau modifie masse, gravité, friction, rebond, gel, CCD, sommeil et surveillance des contacts. Il affiche la vitesse linéaire et l'état de sommeil. L'impulsion et le réveil utilisent `apply_central_impulse()` et `wake_up()`.

Sur `CharacterBody3D`, les vitesses et états sol/mur/plafond/collisions sont affichés. Le contrôleur de gameplay doit appeler `move_and_slide()` au pas physique ; le panneau n'invente pas un contrôleur automatique.

Sur `StaticBody3D`, friction et rebond sont éditables. Une forme de collision `CollisionShape3D` enfant est requise pour participer aux collisions.

Important : les corps de la scène d'édition ne sont pas simulés dans le SceneTree d'édition. Pour valider la gravité, les contacts et les joints, lancer le jeu. Une géométrie visible n'est pas automatiquement une forme physique.

## Contrôle qualité effectué
- Les trois nouvelles unités de compilation (`editor_terrain.cpp`, `editor_navigation.cpp`, `editor_physics.cpp`) passent une vérification syntaxique GCC C++23 avec les en-têtes ImGui/SDL du dépôt.
- `editor_node.cpp` passe également la vérification syntaxique avec les chemins d'inclusion du dépôt.
- Ces vérifications ne remplacent pas un build complet, une exécution Windows/MSVC, ni un test interactif dans l'éditeur.
- Aucun résultat de stabilité/performances en production n'est revendiqué pour le solveur physique ou la navigation.
