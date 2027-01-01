# Guide Navigation 2D / 3D

## Navigation 2D

`NavigationRegion2D` relie une région de scène au maillage polygonal du serveur de navigation. Les polygones convexes sont enregistrés avec un identifiant unique. `NavigationAgent2D` recherche une région parente, met en cache son chemin et fournit `get_next_path_position()` et `get_desired_velocity()`.

L'agent ne déplace pas automatiquement le corps. Le contrôleur de personnage doit appliquer la vitesse désirée à son mouvement physique. Le chemin est invalidé quand la cible ou la révision du maillage change.

## Navigation 3D

`NavigationRegion3D` expose `add_navigation_polygon(id, vertices)`, `remove_navigation_polygon(id)`, `set_navigation_polygon_enabled(id, enabled)` et `find_path(start, target)`. La région utilise un plan local XZ transformé en espace monde. Les sommets du polygone sont donc attendus à hauteur locale nulle.

`NavigationAgent3D` recherche une région parente, garde un chemin en cache et expose `set_target_position`, `get_next_path_position`, `get_desired_velocity`, `is_navigation_finished` et `set_speed`. Comme en 2D, l'agent calcule une direction/vitesse souhaitée ; il ne téléporte pas le personnage et n'est pas un contrôleur physique.

## Exemple de logique d'agent

```cpp
agent->set_target_position(destination);
const Vector3 next = agent->get_next_path_position();
const Vector3 desired_velocity = agent->get_desired_velocity();
// Appliquer desired_velocity au CharacterBody3D dans le pas physique.
```

Ce fragment décrit l'ordre d'utilisation ; le déplacement final appartient au contrôleur du personnage.

## Ce qui n'est pas encore pris en charge

- La navigation 3D est plane (XZ) et ne couvre pas les surfaces inclinées ou multicouches.
- Pas de génération automatique de navmesh à partir des meshes/collisions.
- Pas d'évitement multi-agents, de RVO, d'obstacles dynamiques ni de liens spéciaux.
- Pas de streaming de régions de navigation à grande échelle.
- Le `NavigationServer` bas niveau est une grille A* 4/8 voisins ; les régions 2D/3D utilisent leurs propres structures polygonales. Ne pas confondre ces deux représentations.

## Débogage manuel

Vérifier que l'agent a bien une région ancêtre, que le départ et la destination sont dans un polygone actif et que les identifiants de polygones sont uniques. Si `is_navigation_finished()` est vrai immédiatement, examiner la cible, les coordonnées locales/monde et la géométrie de la région. Si le chemin existe mais le personnage reste immobile, vérifier le contrôleur physique : l'agent ne déplace pas le corps à sa place.
