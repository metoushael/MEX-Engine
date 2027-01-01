# MEX Engine — deuxième lot d'implémentation

Base de travail : `MEX-Engine-modified-phase-1.zip` (issue de MEX Engine 0.16.0).

## Implémentations ajoutées

- **MemoryManager** (`core/memory/`) : allocations alignées, comptage thread-safe des allocations, libérations, mémoire vivante, pic et total cumulatif.
- **ArenaAllocator** (`core/memory/`) : allocation linéaire alignée avec remise à zéro globale et détection de dépassement.
- **Profiler CPU** (`core/profiling/`) : scopes RAII, agrégation thread-safe des appels, temps total/dernier/max et snapshot trié.
- **ResourceCache** (`core/io/resource_cache.h`) : cache générique thread-safe à références faibles, recherche, suppression et purge des entrées expirées.
- **SaveGame** (`core/io/save_game.*`) : conteneur binaire versionné, validation de signature/taille, écriture temporaire puis renommage.
- **NavigationServer** (`servers/navigation/`) : navigation sur grille, A* 4/8 directions, diagonales sans coupe de coin, chemin et coût.
- Tests autonomes ajoutés pour ces services et enregistrement dans CMake.

## Backends graphiques

- Vulkan et Metal restent absents conformément à la demande.
- OpenGL 4.6 et Direct3D 12 ne sont **pas** déclarés implémentés dans ce lot. Le renderer d'origine demeure basé sur SDL2 / OpenGL historique. Le document `docs/architecture/RENDERING_BACKENDS.md` définit le périmètre, mais une implémentation native D3D12 complète nécessite une machine Windows avec SDK D3D12 et une validation GPU réelle.

## Validation

Les nouveaux composants sont vérifiés par compilation C++23 isolée et tests unitaires autonomes. La compilation globale du moteur et l'intégration visuelle de l'éditeur ne sont pas certifiées par ce lot.

## Systèmes toujours à réaliser

Import pipeline complet et importeurs, backend OpenGL moderne, D3D12, joints/CCD/formes de collision, navigation navmesh/agents/évitement, AnimationTree/blend/IK, Audio Mixer, HTTP/TLS/WebSocket/RPC, shaping HarfBuzz/BiDi, plugins natifs, debugger/profiler UI, streaming/terrain/LOD/occlusion/particules GPU et panneaux d'éditeur correspondants.
