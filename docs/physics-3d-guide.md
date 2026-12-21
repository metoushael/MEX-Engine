# Guide Physique 3D

## Architecture

`PhysicsServer3D` possède les espaces, objets de collision, formes, contacts, zones et solveur. Les nœuds de scène dans `scene/3d/physics_body_3d.*` synchronisent leurs transformations et formes avec ce serveur pendant les notifications et pas physiques.

Types de scène :
- `StaticBody3D` : géométrie immobile (sol, mur, décor).
- `RigidBody3D` : corps dynamique intégré par le serveur.
- `CharacterBody3D` : corps contrôlé par le jeu, avec `move_and_slide`.
- `Area3D` : détection de chevauchement sans résolution de collision comme un corps rigide.
- `CollisionShape3D` : forme attachée comme enfant d'un objet de collision.

Formes supportées par le serveur : sphère, boîte, capsule, maillage convexe et maillage concave selon les chemins de collision disponibles. Les corps ont des couches et masques de collision.

## Construire une scène physique

1. Ajouter un `StaticBody3D` pour le sol.
2. Ajouter un `CollisionShape3D` enfant et lui attribuer une forme.
3. Ajouter un `RigidBody3D` pour l'objet dynamique.
4. Lui ajouter son propre `CollisionShape3D`.
5. Vérifier que les couches et masques des deux objets se recouvrent.
6. Lancer le jeu (pas seulement rester en mode édition) : le mode édition désactive volontairement l'inscription des corps dans l'espace physique.

Pour un objet qui tombe, vérifier `mass > 0`, `gravity_scale` non nul, `freeze == false`, et que la forme de collision est active. Pour un objet immobile, appeler `wake_up()` après une modification qui doit le remettre en simulation.

## RigidBody3D

Les propriétés exposées incluent masse, gravité, rebond, friction, amortissement linéaire/angulaire, verrouillage de rotation, CCD, gel, sommeil et surveillance des contacts. Les méthodes de force/impulsion comprennent `apply_central_force`, `apply_central_impulse`, `apply_impulse` et `apply_torque_impulse`.

Le CCD est destiné à réduire le tunneling des corps rapides. Il utilise un balayage par sous-pas dans cette implémentation ; ce n'est pas un solveur analytique à temps d'impact exact.

## CharacterBody3D

Le jeu fournit `velocity`, appelle `move_and_slide()` pendant le pas physique, puis lit `is_on_floor`, `is_on_wall`, `is_on_ceiling` et les collisions de glissement. L'agent de navigation peut fournir une vitesse souhaitée, mais le personnage doit décider comment l'appliquer.

## Pourquoi « la physique ne marche pas » ?

Contrôler dans cet ordre :
- la scène est-elle lancée en mode jeu ? Les corps de la scène éditée ne simulent pas dans le SceneTree d'édition ;
- `PhysicsServer3D` est-il initialisé et le SceneTree possède-t-il un espace 3D ?
- chaque corps possède-t-il un `CollisionShape3D` enfant non désactivé ?
- les couches/masques se rencontrent-ils ?
- le `RigidBody3D` est-il gelé ou endormi ? La gravité est-elle active ?
- le corps statique et le corps rigide ont-ils des transformations cohérentes ?
- le pas physique du SceneTree est-il exécuté ?

Une forme visible dans le viewport n'est pas automatiquement une forme de collision. Il faut un `CollisionShape3D` configuré.

## Limites

La présence de joints (pin, slider, hinge, spring) dans le code ne garantit pas encore que chaque combinaison soit stable ou validée en production. Tester les joints indépendamment. Le moteur ne doit pas être décrit comme ayant une parité complète avec Bullet, PhysX ou Jolt sans tests de robustesse, de stabilité et de performance.
