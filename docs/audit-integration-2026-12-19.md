# Audit d'intégration MEX Engine — 19 décembre 2026

Cette note décrit l'état réellement présent dans l'archive `MEX-Engine-Ben-work-editor-tools.zip`
et les changements ciblés appliqués dans cette reprise. Elle distingue les systèmes existants,
les interfaces d'éditeur et les fonctions qui ne sont pas encore de véritables implémentations GPU,
streaming ou réseau de production.

## Changement appliqué à l'éditeur

Les neuf panneaux spécialisés ajoutés précédemment sont désormais masqués au démarrage :
- Importation
- Mixeur audio
- Graphe d'animation
- Éditeur de matériau
- Débogueur
- Points d'arrêt
- Profileur CPU
- Profileur mémoire
- Gestionnaire d'extensions

Ils sont accessibles individuellement depuis `Affichage > Panneaux spécialisés`.
Leur état d'ouverture est conservé pendant la session. Ils ne sont plus ancrés dans la disposition
initiale par défaut. Les panneaux standards (Scène, Fichiers, Inspecteur, Sortie, Animation,
Moniteur, Vue, Jeu et Script) restent inchangés.

## Audio : ce qui existe déjà

- `AudioServer` décode déjà WAV, Ogg Vorbis et MP3. `AudioStream` et les lecteurs 2D/3D
  consomment ces ressources décodées.
- `AudioServer` possède le mixage des voix, les bus, le routage, les contrôles de volume/pan,
  mute/solo et les effets.
- `AudioEffect` fournit déjà amplification, filtres passe-bas/passe-haut, délai, réverbération,
  distorsion et limiteur.
- `AudioStreamPlayer3D` et `AudioListener3D` fournissent la spatialisation de base, l'atténuation,
  le panoramique, le cône d'émission et le Doppler.
- `servers/audio/audio_mixer.*` est un mélangeur auxiliaire et l'Audio Mixer de l'éditeur pilote
  déjà les bus de `AudioServer`.

## Audio : limites à ne pas masquer

- Les flux actuels sont décodés en mémoire ; il n'existe pas encore de pipeline de lecture
  progressive par blocs avec seek asynchrone et tampon circulaire.
- Le format de configuration des bus n'est pas encore une ressource `AudioBusLayout` persistée
  dans les paramètres du projet.
- La spatialisation 3D actuelle sort en stéréo et n'est pas un système HRTF/multicanal.
- Les zones de réverbération de scène (entrée/sortie d'une zone, priorité et blend) ne sont pas
  encore implémentées. L'effet Reverb existe comme effet de bus, ce qui n'est pas équivalent.

Les nouveaux lecteurs proposés ne doivent donc pas être ajoutés : les lecteurs audio existent déjà.
La prochaine extension audio doit étendre `AudioServer` et réutiliser `AudioStream`/les lecteurs.

## Particules, terrain et monde : ce qui existe déjà

- `GPUParticles2D` et `GPUParticles3D` sont enregistrés dans les types de scène.
- `ParticleProcessMaterial` expose direction, gravité, spread, vitesse initiale, damping et couleurs.
- `Terrain3D`, `TerrainData`, `TerrainChunk` et `TerrainLOD` construisent des chunks et choisissent
  un niveau de détail selon la distance.
- `WorldRegion3D`, `WorldStreamer` et `VisibilityManager` existent.
- Le rendu des particules n'est pas encore une simulation compute GPU : le code actuel simule les
  particules côté CPU et synchronise des ressources de rendu. Le nom `GPUParticles` ne doit pas
  être interprété comme la preuve d'un backend compute.
- Le streaming monde actuel reste limité : le chargement de scène et la gestion des références
  partagées/budgets ne constituent pas encore un pipeline complet ResourceLoader + JobScheduler +
  SceneTree + Navigation + Physics avec déchargement sûr des ressources utilisées.
- Le terrain n'est pas encore un système de monde ouvert complet avec édition, sculpt, collision
  optimisée, streaming de chunks et budgets mémoire.

## Réseau : ce qui existe déjà

- TCP (`StreamPeerTCP`, `TCPServer`) et UDP (`PacketPeerUDP`) sont présents dans `core/io/net_socket.*`.
- HTTP/1.1 synchrone et WebSocket framing/handshake sont présents dans `core/io/network/`.
- La couche TLS est explicitement incomplète : `HTTPRequest` rejette HTTPS tant qu'un fournisseur
  TLS n'est pas intégré.
- Il n'existe pas encore de serveur réseau de haut niveau pour RPC, synchronisation d'état,
  réplication de nœuds, autorité serveur, prédiction/réconciliation ou sessions multijoueur.

## Connexions d'éditeur déjà présentes et limites

- Audio Mixer -> `AudioServer` : connexion réelle aux bus existants.
- CPU Profiler -> `mex::profiling::Profiler` : lecture des scopes enregistrés.
- Memory Profiler -> `MemoryManager` : lecture des statistiques suivies.
- Plugin Manager -> `PluginManager` : chargement/déchargement natif.
- Import Dock -> `ImportPipeline` et importeurs intégrés : validation/import de formats pris en
  charge, avec les limites de conversion déjà documentées.
- Animation Graph : son interface de graphe/prévisualisation n'est pas encore entièrement liée
  à la sélection d'un modèle, au squelette réel et au viewport 3D.
- Material Editor : contrôles PBR d'interface présents, mais pas encore édition transactionnelle
  d'une ressource Material utilisée par les backends.
- Debugger/Breakpoints : interfaces présentes, mais pas encore attachées au runtime de scripts
  avec interception effective des points d'arrêt.

## Points qui restent à réaliser

1. Audio streaming par blocs, layout de bus sérialisable, zones de réverbération et spatialisation
   avancée, en réutilisant les lecteurs existants.
2. Backend compute réel pour particules, avec backend de repli CPU clairement identifié.
3. Streaming de monde asynchrone et sûr : snapshots de travail, jobs annulables, installation sur
   le thread SceneTree, références fortes pendant l'utilisation, budgets et éviction contrôlée.
4. Terrain ouvert : streaming de chunks, collisions, outils d'édition et intégration du LOD.
5. Réseau de haut niveau : transport sécurisé via fournisseur TLS, RPC, réplication et modèle
   d'autorité/synchronisation multijoueur.
6. Terminer les connexions Animation Graph, Material Editor et Debugger décrites ci-dessus.

## Validation

Les modifications de visibilité des panneaux ont été vérifiées par inspection des sources et du
diff. Aucun build complet MSVC/Visual Studio ni test interactif n'est revendiqué ici. La compilation
du projet doit être effectuée dans Visual Studio avant de considérer cette archive comme validée.
