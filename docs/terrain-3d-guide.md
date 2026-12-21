# Guide Terrain 3D

## Classes

- `TerrainData` stocke une grille de hauteurs, la largeur/profondeur et la taille d'une cellule. Il fournit `create`, `set_height`, `get_height`, `sample_height` et `generate_noise`.
- `Terrain3D` est un `Node3D` qui possède un `TerrainData`, découpe ses données en `TerrainChunk` et choisit un niveau LOD.
- `TerrainChunk` construit le mesh d'une portion du terrain.
- `TerrainLOD` choisit le pas d'échantillonnage selon la distance.
- `VisibilityManager` élimine les chunks hors du champ de visibilité calculé.

## Démarrage

Créer un nœud `Terrain3D` dans une scène 3D. À la construction, le nœud crée un terrain de démonstration de 65 × 65 échantillons et génère un relief déterministe. Pour remplacer ces données, créer un `TerrainData`, appeler `create(width, depth, cell_size)`, remplir les hauteurs, puis appeler `Terrain3D::set_terrain_data`. Régler `chunk_size` puis appeler `regenerate` après une modification des données.

Exemple C++ indicatif avec les API publiques :
```cpp
Ref<TerrainData> data;
data.instantiate();
data->create(257, 257, 1.0f);
data->generate_noise(42, 12.0f, 0.035f);

Terrain3D *terrain = memnew(Terrain3D);
terrain->set_terrain_data(data);
terrain->set_chunk_size(32);
```

Le nœud doit ensuite être ajouté à un `SceneTree` pour générer ses chunks et mettre à jour le LOD en fonction de la caméra 3D courante.

## Fonctionnement du LOD

Les distances proches/moyennes/lointaines sont actuellement des seuils internes (`80`, `180`, `350`). Chaque chunk choisit un niveau de détail en fonction de la distance caméra et peut être masqué par le `VisibilityManager`. Le découpage en chunks n'est pas encore un système de terrain mondial infini.

## Limites

- Pas encore d'outils de sculpture/peinture de terrain dans l'éditeur.
- Pas de collision terrain dédiée synchronisée automatiquement avec les chunks.
- Pas de streaming asynchrone de chunks terrain avec budgets mémoire et éviction.
- Pas de couches de textures, splat maps, matériaux terrain spécialisés ou végétation procédurale intégrée.
- Les seuils LOD ne sont pas encore exposés comme propriétés configurables dans l'inspecteur.
- Le panneau Terrain dédié n'est pas encore fourni dans cette archive : le nœud et ses API runtime existent, mais il ne faut pas présenter une fenêtre d'édition inexistante comme fonctionnelle.

## Validation

Créer un terrain avec plusieurs dimensions, vérifier les limites de grille, changer la taille de chunk, régénérer, déplacer la caméra et vérifier le changement de LOD. Tester également les terrains très petits et les tailles non multiples de la taille de chunk. La collision et le streaming doivent être testés séparément lorsqu'ils seront implémentés.
