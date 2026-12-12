# Prototype raster Skia isolé

**État : expérimental, non utilisé par le renderer MEX.** L’option de build est désactivée par défaut. Ce prototype vérifie uniquement une surface raster CPU Skia et son interface avec un consommateur C++17; il ne remplace ni `RenderingServer`, ni `Texture2D`, ni ImGui.

## Pourquoi une frontière C

MEX reste en C++17. Le snapshot Skia testé (`30857d4a43784afd2f81f4f9f1c518c3b2ee8258`) utilise C++20 dans ses en-têtes publics (`concept`, `requires`, `std::remove_cvref_t`). Une inclusion directe depuis MEX échoue donc en C++17. Le prototype compile `experimental/skia_raster/skia_raster_bridge.cpp` séparément en C++20 et expose seulement des types et fonctions C simples; `tests/graphics/skia_raster_smoke.cpp` consomme cette API en C++17.

## Fonctionnalités limitées

- Crée une surface `SkSurfaces::Raster` en CPU. `mex_skia_raster_create()` produit du RGBA8 prémultiplié; la variante expérimentale `mex_skia_raster_create_with_alpha(..., MEX_SKIA_RASTER_ALPHA_STRAIGHT, ...)` produit directement du RGBA8 à alpha droit.
- Expose `clear`, `fill_rect` et une vue de pixels en lecture seule (`peekPixels`), qui indique son mode alpha. Les couleurs données à l’API sont toujours RGBA à alpha droit.
- Refuse les dimensions invalides, non finies ou supérieures à **64 Mio** de pixels RGBA; ne traverse pas la frontière C++ les types Skia ni les exceptions.
- La vue de pixels reste valide jusqu’au prochain dessin/effacement sur sa surface ou à la destruction de celle-ci.
- Aucun upload SDL ni intégration aux ressources/RID dans le renderer MEX; le benchmark séparé teste une texture streaming. Pas de texte/polices, décodage d’images, SVG, PDF, GPU ou rendu par frame dans le moteur.

## Activer le pont et le test isolés

Skia doit être compilé localement avec GN/Ninja au préalable. CMake ne récupère pas Skia et ne lance pas `git-sync-deps` :

```sh
cmake -S . -B build-skia \
  -DMEX_ENABLE_SKIA_RASTER_PROTOTYPE=ON \
  -DMEX_SKIA_SOURCE_DIR=/chemin/vers/skia \
  -DMEX_SKIA_BUILD_DIR=/chemin/vers/skia/out/MexRaster
cmake --build build-skia --target mex-essais-skia
ctest --test-dir build-skia --output-on-failure -R skia_raster_prototype
```

Le projet doit aussi résoudre SDL2 comme pour un build MEX ordinaire. L’option ne lie pas Skia à `mex_engine` ou à `mex`; elle ajoute la bibliothèque de pont et son test. `MEX_ENABLE_SKIA_RASTER_PROTOTYPE` vaut `OFF` par défaut. Le benchmark manuel est contrôlé séparément par `MEX_ENABLE_SKIA_SDL_BENCHMARK=OFF` et requiert le prototype activé. Le prototype est explicitement refusé pour Android et Emscripten, et ces plateformes ne sont pas validées.

Les fichiers `libskia` et `libskcms` doivent provenir d’un build Skia compatible avec le même compilateur, ABI et profil GN. Le profil utilisé pour l’essai est celui d’un build raster CPU minimal (Ganesh, Graphite, GL, Vulkan, Dawn, fontes, ICU/HarfBuzz, codecs externes, SVG, PDF, Skottie et outils désactivés). Si le profil change, les définitions publiques Skia transmises par la cible CMake doivent être réévaluées.

## Benchmark SDL isolé

Le benchmark est une cible manuelle, pas un test CTest : les temps dépendent de la machine. Il compare 128 rectangles semi-transparents identiques par frame : raster Skia + upload streaming SDL (`SDL_UpdateTexture` ou `SDL_LockTexture`) + copie/présentation, contre 128 appels `SDL_RenderGeometry` + présentation. Il isole aussi le temps de raster, de conversion alpha et d’upload. Il ne traverse pas `RenderingServer` et ne modifie pas le moteur.

```sh
cmake -S . -B build-skia \
  -DMEX_ENABLE_SKIA_RASTER_PROTOTYPE=ON \
  -DMEX_ENABLE_SKIA_SDL_BENCHMARK=ON \
  -DMEX_SKIA_SOURCE_DIR=/chemin/vers/skia \
  -DMEX_SKIA_BUILD_DIR=/chemin/vers/skia/out/MexRaster
cmake --build build-skia --target mex-skia-sdl-benchmark
xvfb-run -a ./build-skia/bin/mex-skia-sdl-benchmark --frames 30
```

Le benchmark vérifie aussi l’alpha sur un échantillon SDL : les pixels prémultipliés envoyés tels quels avec `SDL_BLENDMODE_BLEND` sont incorrects; l’alpha droit (conversion CPU ou surface Skia `kUnpremul`) correspond au mélange SDL. Un mode de mélange prémultiplié personnalisé est accepté par le pilote OpenGLES2 testé, mais refusé par le pilote logiciel, donc il ne constitue pas un repli portable.

Dans l’essai Linux x86-64, les médianes indiquent que le chemin Skia complet reste plus lent que les 128 appels `SDL_RenderGeometry`, y compris avec une surface Skia à alpha droit et sans conversion. Le backend SDL « accéléré » rapporté était **llvmpipe (rendu logiciel CPU)** sous Xvfb, pas une carte graphique réelle. Voir le rapport final et `/home/user/MEX-Skia-SDL-Benchmark.csv` pour les mesures détaillées; elles ne prédisent pas les performances sur GPU matériel.

## Environnement et licence

Le build validé a utilisé Skia au commit `30857d4a43784afd2f81f4f9f1c518c3b2ee8258` (snapshot `main`, pas une version sémantique), GN `2175 (b2afae122eeb)`, Ninja `1.13.2`, GCC `14.2.0` et CMake `3.31.6`, sous Linux x86-64. La compilation de `ninja skia` a réussi sans synchroniser les dépendances optionnelles Skia. L’archive statique Skia produite est volumineuse; elle n’est ni vendue ni ajoutée au dépôt MEX.

Skia est sous licence BSD 3-Clause. Elle n’a pas été ajoutée à la liste des licences de l’exécutable MEX, car celui-ci ne lie pas Skia. Avant toute intégration ou distribution d’un binaire qui l’embarque, ajouter et vérifier les mentions de licence et les avis des composants réellement activés.

## Décision avant toute intégration runtime

Le benchmark a déjà comparé des textures streaming réutilisées. Il n’a pas montré de gain de débit Skia pour les rectangles simples; le chemin MEX reste inchangé et constitue le choix recommandé pour ce cas. `Texture2D::set_rgba()` recrée actuellement la texture SDL et n’a pas été appelé par le prototype. Toute nouvelle intégration devrait viser une fonctionnalité 2D précise que SDL ne fournit pas, puis être testée sur une vraie carte graphique et du matériel modeste; ces résultats Xvfb/llvmpipe ne suffisent pas à justifier une intégration runtime.
