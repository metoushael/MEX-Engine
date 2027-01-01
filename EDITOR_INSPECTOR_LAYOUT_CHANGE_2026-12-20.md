# Réorganisation définitive des outils dans l’Inspecteur — 20 décembre 2026

- Suppression des fenêtres autonomes Terrain 3D, Navigation 3D, Physique 3D et Éditeur de matériau.
- Suppression des quatre implémentations de fenêtres et de leurs identifiants ImGui. Elles ne peuvent donc plus être ouvertes comme docks indépendants.
- Terrain3D : données, taille des chunks, reconstruction, génération de relief et sculpture par échantillons sont regroupés dans Propriétés.
- NavigationRegion3D / NavigationAgent3D : gestion des polygones et réglages/diagnostics de l’agent sont regroupés dans Propriétés.
- Physique : paramètres des corps dynamiques (RigidBody3D), statiques (StaticBody3D) et contrôlés (CharacterBody3D) sont regroupés dans Propriétés.
- MeshInstance3D : réglages PBR du matériau de remplacement sont regroupés dans Propriétés.
- Les panneaux Animation et Audio restent autonomes.

La compilation syntaxique de `editor/editor_inspector.cpp` avec GCC C++23 a réussi. La compilation de `editor/editor_node.cpp` n’a pas pu être vérifiée dans cet environnement, car les en-têtes SDL2 ne sont pas installés. Aucun succès de build complet n’est revendiqué.
