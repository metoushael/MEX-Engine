# MEX Engine — décision d'architecture des backends graphiques

## Périmètre retenu

- **OpenGL 4.6 Core** : backend moderne visé sur les plateformes et GPU qui le prennent en charge.
- **Direct3D 12** : backend natif visé pour Windows.
- **Vulkan : exclu du périmètre.**
- **Metal : exclu du périmètre.**

Cette décision ne signifie pas que les deux backends visés sont déjà implémentés.

## État réel de la base 0.16.0

Le rendu actuel est fortement lié à SDL2 :

- `DisplayServer` crée et conserve un `SDL_Renderer`.
- Le rendu 2D et les présentations de fenêtres passent par les API SDL_Renderer.
- `servers/gl_api.h` expose un sous-ensemble manuel d'OpenGL 2.1 / OpenGL ES 2.
- `servers/rendering_server_3d.cpp` charge les fonctions par `SDL_GL_GetProcAddress`.
- Les shaders 3D utilisent actuellement GLSL 1.20 sur desktop et GLSL ES 1.00 sur les plateformes concernées.
- La sélection SDL peut choisir un pilote nommé `direct3d` ou `direct3d11`, mais cela ne constitue **pas** un backend MEX natif Direct3D 12.

## Conséquences techniques

### OpenGL 4.6

Une mise à niveau réelle demande plus qu'un changement de numéro de version :

1. créer un contexte OpenGL Core avec des attributs de contexte explicites ;
2. remplacer/compléter le chargeur manuel par un chargeur adapté aux fonctions OpenGL modernes ;
3. migrer les shaders vers une version GLSL cohérente ;
4. remplacer les chemins legacy par VAO, VBO/IBO et les états modernes nécessaires ;
5. vérifier les formats, framebuffer, synchronisation et ressources ;
6. conserver une stratégie de compatibilité pour les plateformes qui n'exposent pas OpenGL 4.6.

OpenGL 4.6 ne sera déclaré pris en charge qu'après tests sur de vrais pilotes matériels. WebGL/OpenGL ES et macOS ne doivent pas être annoncés comme OpenGL 4.6.

### Direct3D 12

Le backend D3D12 doit être natif et séparé du chemin SDL_Renderer :

- périphérique D3D12, adaptateur DXGI et queue de commandes ;
- swap chain DXGI liée à la fenêtre SDL via le HWND Windows ;
- heaps/descripteurs, buffers, textures et barrières de ressources ;
- root signatures, PSO et compilation HLSL/DXIL via DXC ;
- synchronisation GPU par fences et gestion des frames en vol ;
- présentation, redimensionnement, pertes de périphérique et libération des ressources ;
- intégration avec les abstractions communes de ressources et de passes.

D3D12 est Windows-only. Les autres plateformes continueront d'utiliser le backend disponible.

## État de la sous-étape 1.1 (branche de travail)

Implémenté dans le dépôt :
- Espace tangent **MikkTSpace** vendored (`thirdparty/mikktspace/`, licence zlib, correctif UB sur décalage 32 bits) et calcul automatique dans `Mesh::_commit` via `scene/resources/tangent_space.{h,cpp}`.
- Conversions exactes **sRGB ↔ linéaire** (`core/math/srgb.h`, norme IEC 61966-2-1).
- Propriétés PBR **métallique-rugosité** étendues sur `RenderingServer3D::MaterialData`, `StandardMaterial3D` et `GLTFData` (`metallic_roughness_texture`, `normal_texture`, `normal_scale`, `occlusion_texture`, `occlusion_strength`, `emission_texture`, `alpha_mode`, `alpha_scissor_threshold`).
- Double cache texture 3D sRGB / linéaire dans `Texture2D`.
- Réglage `rendering/3d/backend` (`"auto"`, `"gl45"`, `"legacy"`, surchargeable par `MEX_RENDER_BACKEND`).
- Shaders GLSL 4.50 core (`servers/shaders/3d/*.glsl`) embarqués via `cmake/embarquer_shaders.cmake`.
- Chargeur `servers/rendering/gl_api_45.{h,cpp}` et backend `GL45Backend3D` (HDR `RGBA16F`, tone mapping ACES, IBL analytique, ombres PCF).
- Sélection runtime dans `RenderingServer3D::init()` avec repli automatique vers le chemin legacy OpenGL 2.1 / GLES2.

Tests vérifiés localement :
- `tests/rendering/test_tangents.cpp` exécuté avec ASan + UBSan (`-fno-sanitize-recover=all`) → **OK**.
- Vérification syntaxique `g++ -std=c++23 -fsyntax-only` sur les fichiers C++ ajoutés/modifiés → **OK**.

Reste à valider hors sandbox :
- Build CMake complet (CI / machine avec CMake).
- Validation visuelle et tests de rendu GPU sur pilotes matériels OpenGL 4.5.

## Architecture cible

```text
RenderingServer
    |
RenderingBackend (contrat commun)
    |
    +-- OpenGLBackend (OpenGL 4.6 Core)
    |
    +-- D3D12Backend (Windows / DXGI / D3D12)
```

Le contrat commun doit rester indépendant des types GL et D3D12. Les objets natifs propres à chaque API restent confinés dans leur backend.

## Ordre de réalisation

1. caractériser les appels de rendu actuels et leurs dépendances SDL ;
2. définir le contrat commun minimal sans casser le rendu actuel ;
3. isoler le backend OpenGL existant, puis le moderniser progressivement ;
4. valider le backend OpenGL sur Windows et Linux ;
5. ajouter le backend D3D12 sur Windows ;
6. ajouter des tests de ressources, présentation, redimensionnement et cycle de vie ;
7. seulement ensuite migrer les fonctionnalités avancées (render graph, GPU-driven rendering, occlusion).

Aucune fonctionnalité ne doit être déclarée prise en charge si elle n'a pas été compilée et testée sur la plateforme correspondante.
