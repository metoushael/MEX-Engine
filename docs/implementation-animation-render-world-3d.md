# Animation, rendu, monde et systèmes 3D

Ce lot poursuit les demandes de l'utilisateur dans les familles animation, rendu/LOD, monde/streaming, physique et navigation 3D.

## Animation et éditeur

- L'éditeur Animation accepte maintenant la création de clés événementielles `Chemin:méthode`, avec un argument texte facultatif, et dessine leurs marqueurs dans la timeline.
- Les pistes de méthodes sont sauvegardées dans les données d'`AnimationPlayer` et appelées au runtime quand la lecture franchit leur temps. La prévisualisation/scrub de l'éditeur n'appelle pas ces méthodes pour éviter d'exécuter des effets de gameplay pendant l'édition.
- Blend spaces, graphe d'animation visuel, IK et retargeting restent à faire.

## Rendu et mondes

- `MeshInstance3D::set_lod_mesh(distance, mesh)` et la propriété sérialisable `lod_levels` ajoutent des niveaux LOD ordonnés par distance caméra. Le niveau actif est mis à jour pendant le traitement interne et le matériau du niveau sélectionné est utilisé.
- `WorldRegion3D` charge une PackedScene quand la caméra active approche et demande sa libération au-delà d'une distance supérieure, avec hystérésis et état d'erreur.
- Le chargement de ressource reste synchrone sur le thread principal. Streaming asynchrone coordonné avec JobScheduler, gestion de références partagées, terrain, occlusion et budgets LOD restent à faire.

## Physique et navigation 3D

- `RigidBody3D` expose le CCD et balaie la translation au pas fixe par le test de mouvement/collision existant, puis retire la composante de vitesse dirigée vers l'obstacle.
- `NavigationRegion3D` et `NavigationAgent3D` exposent les polygones et chemins au SceneTree, avec conversion des transforms monde et vitesse souhaitée pour le contrôleur physique.
- La navigation 3D actuelle est un plan local XZ transformé : les sommets doivent avoir une hauteur locale nulle. Les navmeshes inclinés/multicouches, génération automatique, évitement multi-agents, collision par maillage/concave et joints 3D restent à développer.

## Vérifications

Des tests sources couvrent CCD 3D, LOD, région de monde et chemins 3D. Aucun build ou test n'a été exécuté; l'utilisateur réserve la compilation à Visual Studio.
