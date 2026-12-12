# Navigation de scène 2D

`NavigationRegion2D` connecte le maillage polygonal de `servers/navigation` à
l'arbre de scène. Les polygones convexes sont exprimés dans les coordonnées
locales de la région et les chemins sont retournés en coordonnées globales.
Les identifiants de polygones doivent être uniques dans une région.

`NavigationAgent2D` cherche une région parmi ses parents. Après avoir défini
`target_position`, le contrôleur peut appeler `get_next_path_position()` et
`get_desired_velocity()` pendant son traitement physique. L'agent ne déplace
pas de corps et ne téléporte pas le nœud : le contrôleur reste responsable de
l'application de cette vitesse par la physique.

Le cache du chemin est invalidé quand la cible change ou qu'un polygone est
ajouté, retiré ou activé/désactivé. Le maillage actuel est 2D, polygonal et
convexe ; il n'offre pas encore l'évitement multi-agents ni la génération de
navmesh depuis les collisions.

