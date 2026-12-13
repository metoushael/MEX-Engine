# Animation, rendu, monde et systèmes 3D

Ce lot poursuit les demandes de l'utilisateur dans les familles animation, rendu/LOD, monde/streaming, physique et navigation 3D.

## Animation et éditeur

- L'éditeur Animation accepte maintenant la création de clés événementielles `Chemin:méthode`, avec un argument texte facultatif, et dessine leurs marqueurs dans la timeline.
- Les pistes de méthodes sont sauvegardées dans les données d'`AnimationPlayer` et appelées au runtime quand la lecture franchit leur temps. La prévisualisation/scrub de l'éditeur n'appelle pas ces méthodes pour éviter d'exécuter des effets de gameplay pendant l'édition.
- Le dock Animation reconnaît maintenant `AnimationTree` et édite ses états, l'état initial et leurs transitions (paramètre, seuil, sens de comparaison et fondu). Un canvas auto-organisé dessine les nœuds et flèches, indique l'état actif et initial et permet de sélectionner, définir l'état initial et supprimer un nœud. Il configure aussi les samples 1D/2D à partir des clips de l'AnimationPlayer lié, leurs positions de lecture et l'activation du blend space. `state_machine_data` persiste atomiquement les états, l'état initial, les transitions et les samples 1D/2D sous forme d'une propriété sérialisable. Le placement manuel persistant des nœuds et le tracé visuel des blend spaces restent à faire.
- `AnimationStateMachine` garde maintenant l'état initial séparé de l'état actif, le rétablit lors de `reset()` et sérialise l'état initial configuré même après des transitions; les tests sources vérifient transition, remise à zéro et rechargement.
- `SkeletonRetargeter3D` copie les poses entre deux squelettes en alignant les noms d'os ou une table de correspondance explicite. Il applique la rotation source relativement à son repos sur la rotation de repos cible, transfère le déplacement local relatif au repos et peut mélanger échelle et poids. Il s'exécute comme nœud de scène; un test source couvre le remappage, le poids, les trois canaux et les suppressions de correspondance.
- `AnimationTree` conserve les références vers `AnimationPlayer` et `Skeleton3D` sous forme d'`ObjectID`, revalidées par `ObjectDB` avant chaque avance. La suppression ou le détachement d'une cible ne laisse plus de pointeur brut réutilisé; le test source supprime le lecteur puis avance l'arbre sans cible.

## Rendu et mondes

- `MeshInstance3D::set_lod_mesh(distance, mesh)` et la propriété sérialisable `lod_levels` ajoutent des niveaux LOD ordonnés par distance caméra. Le niveau actif est mis à jour pendant le traitement interne et le matériau du niveau sélectionné est utilisé.
- `WorldRegion3D` charge une PackedScene quand la caméra active approche et demande sa libération au-delà d'une distance supérieure, avec hystérésis et état d'erreur.
- Le chargement de ressource reste synchrone sur le thread principal. Streaming asynchrone coordonné avec JobScheduler, gestion de références partagées, terrain, occlusion et budgets LOD restent à faire.

## Physique et navigation 3D

- `RigidBody3D` expose le CCD. Le serveur balaie la translation et la rotation cumulée par sous-pas dont la longueur suit la taille des formes; au contact, il applique une impulsion linéaire/angulaire avec réveil d'un corps dynamique touché. Le test source couvre la traversée d'un petit obstacle et un corps fin qui tourne presque d'un tour complet pendant un seul pas.
- `NavigationRegion3D` et `NavigationAgent3D` exposent les polygones et chemins au SceneTree, avec conversion des transforms monde et vitesse souhaitée pour le contrôleur physique.
- La navigation 3D actuelle est un plan local XZ transformé : les sommets doivent avoir une hauteur locale nulle. Les navmeshes inclinés/multicouches, génération automatique, évitement multi-agents, collision par maillage/concave et joints 3D restent à développer.

## Vérifications

Des tests sources couvrent CCD 3D, LOD, région de monde et chemins 3D. Aucun build ou test n'a été exécuté; l'utilisateur réserve la compilation à Visual Studio.
