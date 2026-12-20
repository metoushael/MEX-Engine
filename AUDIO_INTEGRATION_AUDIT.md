# Audit de l'extension audio — 19 décembre 2026

## État confirmé dans cette archive

- `AudioServer` reste le moteur de mixage : voix PCM stéréo, bus, routage, mute/solo, effets, crête et décodage WAV/Ogg/MP3.
- Les lecteurs `AudioStreamPlayer` et `AudioStreamPlayer3D` restent les lecteurs de scène ; aucun second système de lecture n'a été ajouté.
- `AudioStreamPlayer3D` possède déjà atténuation, panoramique stéréo, cône d'émission, Doppler et choix d'un `AudioListener3D` (ou de la caméra 3D courante).
- Le panneau Audio Mixer est ouvert depuis `Affichage > Panneaux spécialisés > Mixeur audio` et est masqué au démarrage.

## Modifications de cette passe

- Le Mixeur audio a été restructuré et enrichi.
- Il permet maintenant d'ajouter les effets réellement déclarés dans `servers/audio_effects.h` : amplification, passe-bas, passe-haut, delay, reverb, distortion et limiter.
- Les paramètres de ces effets sont modifiables depuis le panneau.
- Chaque effet peut être activé/désactivé et supprimé de la chaîne.
- Les commandes de bus existantes (nom, volume, mute, solo, bypass, send) et le niveau de crête sont conservés.
- Les guides audio, terrain, navigation, physique et panneaux spécialisés ont été ajoutés dans `docs/`.

## Limites à ne pas masquer

- La sortie actuelle est stéréo. Ce n'est pas une chaîne HRTF/binaurale ni un système multicanal.
- Le vumètre est une crête par bloc, pas un analyseur spectral ni un compteur LUFS.
- Le streaming audio progressif depuis disque, l'automation temporelle, les snapshots de mixage, la sérialisation d'un layout de mixage et les zones de réverbération spatiales ne sont pas attestés comme terminés.
- `AudioSpatializer` est un utilitaire de calcul ; ne pas le présenter comme un système autonome de spatialisation branché à tous les lecteurs.
- La reverb de bus est une reverb globale du bus, pas une simulation de pièce liée à `Area3D`.

## Vérification exécutée

- `g++ -std=c++23 -I. -Ithirdparty/imgui -fsyntax-only editor/audio/editor_audio_mixer.cpp` : réussi dans l'environnement Linux.
- Une configuration CMake complète a été tentée, mais a dépassé la fenêtre d'exécution disponible pendant les vérifications SDL2 ; aucun résultat de build global ne peut être revendiqué.
- Aucun test interactif sous Windows/Visual Studio ni test de sortie audio matérielle n'a été effectué dans cette session.

## Vérifications à faire sous Visual Studio

1. Reconfigurer le projet CMake avec l'option d'éditeur activée.
2. Compiler la cible principale en Debug puis Release.
3. Ouvrir le Mixeur, créer un bus et essayer chaque effet.
4. Tester mute/solo, routage, bypass et suppression d'effets en lecture.
5. Tester les lecteurs 2D/3D avec un périphérique réel.
