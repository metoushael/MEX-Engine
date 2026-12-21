# MEX Engine — outils spécialisés supplémentaires

Date : 19 décembre 2026

## Ajouts de cette livraison

Les trois panneaux Terrain 3D, Navigation 3D et Physique 3D sont ajoutés à `Affichage > Panneaux spécialisés`. Ils sont masqués au démarrage et agissent sur le nœud sélectionné.

- `editor/terrain/editor_terrain.*` : édition de `TerrainData`, génération de bruit, réglage des chunks, sculpture additive/soustractive par brosse radiale sur coordonnées X/Z.
- `editor/navigation/editor_navigation.*` : création/suppression/activation de polygones XZ dans `NavigationRegion3D`, réglage de cible/vitesse et inspection des résultats de `NavigationAgent3D`.
- `editor/physics/editor_physics.*` : inspection et modification des propriétés `RigidBody3D`, impulsion, réveil, lecture des états `CharacterBody3D` et réglage friction/rebond `StaticBody3D`.
- `editor/editor_node.*` : entrées de menu et appels des panneaux.
- `docs/editor-terrain-navigation-physics.md` : guide d'utilisation, limites et validation.

## Contrôles

Vérification syntaxique GCC C++23 réussie pour les trois nouveaux `.cpp` et `editor/editor_node.cpp`. Les deux avertissements observés dans `editor_node.cpp` concernent une conversion enum/float préexistante dans les calculs de largeur de barre d'outils.

La configuration CMake complète ne passe pas dans cet environnement Linux : SDL2 bundled demande l'en-tête système `X11/extensions/Xext.h` (paquet de développement Xext absent). Par conséquent, aucun build complet ni test graphique runtime n'est revendiqué.

## Limites à traiter dans une phase de production

- Terrain : pinceau directement dans le viewport, undo/redo, collisions synchronisées, peinture de couches/splat maps, streaming et budgets de chunks.
- Navigation : génération/baking de NavMesh depuis géométrie, obstacles dynamiques, liens spéciaux, évitement multi-agents/RVO, navigation multicouche et streaming.
- Physique : visualisation des contacts/joints, inspection des espaces, simulation de prévisualisation isolée, bancs de stabilité et de performance.
- Qualité générale : exécution des tests du dépôt, build MSVC/Visual Studio, tests interactifs de scènes de démonstration et vérification des régressions.

Ces limites sont intentionnellement explicites : les panneaux ajoutés commandent les API existantes, mais ne prétendent pas que les fonctionnalités runtime absentes sont déjà implémentées.
