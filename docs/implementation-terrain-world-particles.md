# Terrain, monde et particules

## Intégration

Les sources de `scene/` et `servers/` sont intégrées par le `GLOB_RECURSE` du
CMake principal. Les types utilisables depuis le système de classes sont
inscrits dans `scene/register_scene_types.cpp`.

- `GPUParticles2D` expose un émetteur paramétrable, une simulation à durée de
  vie, gravité, vitesse initiale et dessin via le CanvasItem.
- `GPUParticles3D` simule les particules, puis soumet leurs instances de mesh
  au `RenderingServer3D`.
- `ParticleProcessMaterial` regroupe les paramètres de direction, dispersion,
  gravité, vitesse, amortissement et couleurs.
- `TerrainData` conserve les hauteurs dans un conteneur utilisant
  `MemoryAllocator`, fournit l'échantillonnage bilinéaire et une génération de
  relief déterministe.
- `Terrain3D` découpe les données en `TerrainChunk`. `TerrainLOD` détermine le
  niveau selon la distance et chaque chunk reconstruit son mesh avec un pas
  adapté.
- `WorldStreamer` collecte les régions, soumet le calcul de distance au
  `JobScheduler`, puis applique les chargements/déchargements sur le thread
  principal. Aucun worker ne modifie le SceneTree ou n'appelle le renderer.
- `WorldRegion` charge et libère sa scène, et retire sa référence du streamer
  lorsqu'elle quitte l'arbre.
- `VisibilityManager` expose le test de visibilité par distance et cône caméra
  ainsi que le culling d'une liste de candidats.

## Mémoire et concurrence

Les buffers persistants des particules, les hauteurs du terrain et les listes
principales du streamer utilisent `mex::memory::MemoryAllocator`, donc les
allocations sont comptabilisées par `MemoryManager`. Les ressources GPU restent
possédées par `RenderingServer3D` et sont libérées lors de la sortie de l'arbre.
Le worker du streamer ne reçoit qu'un snapshot de positions et de distances ;
les pointeurs de nœuds ne sont consultés et modifiés que sur le thread principal.

## Limites du backend actuel

Le `RenderingServer3D` actuel n'expose pas d'API compute shader ni de buffers de
simulation GPU. Par conséquent, les particules 2D et 3D sont simulées sur CPU ;
le rendu 3D est soumis sous forme d'instances de mesh GPU. Le nom historique
`GPUParticles*` est conservé pour l'API et l'évolution future, mais cette
implémentation ne prétend pas être une simulation compute GPU. Le terrain
utilise le chemin mesh existant. Un véritable compute backend nécessite une
extension explicite du RenderingServer et de ses backends graphiques.

## Vérifications

`tests/animation/test_terrain_world_systems.cpp` couvre les données du terrain,
le sampling, les niveaux LOD, le culling et les propriétés de base des émetteurs.
