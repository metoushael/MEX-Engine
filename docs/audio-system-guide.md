# Guide du système audio MEX Engine

## Architecture réelle

Le système audio est piloté par `AudioServer` (`servers/audio_server.*`). Il ouvre un périphérique SDL2 et mélange des voix PCM stéréo flottantes par blocs. Chaque voix possède un volume, un pitch, un panoramique, un bus, une position de lecture et les états lecture/pause/boucle.

Le graphe de mixage est constitué de bus. `Master` est le bus 0 et ne peut pas être supprimé. Les autres bus peuvent être renommés, recevoir un volume en dB, être muets/solo, contourner leurs effets et envoyer leur signal vers un autre bus. Les bus de destination sont normalisés par le serveur afin d'éviter les cycles de routage.

Les effets sont des ressources `AudioEffect` traitées dans le fil audio. Les types présents sont :
- `AudioEffectAmplify` : gain en décibels ;
- `AudioEffectLowPassFilter` / `AudioEffectHighPassFilter` : filtrage et résonance ;
- `AudioEffectDelay` : délai avec feedback et mélange dry/wet ;
- `AudioEffectReverb` : réverbération algorithmique ;
- `AudioEffectDistortion` : saturation ;
- `AudioEffectLimiter` : plafond de niveau.

## Utiliser le Mixeur de l'éditeur

Ouvrir **Affichage > Panneaux spécialisés > Mixeur audio**. Le panneau est volontairement masqué au démarrage.

1. Ajouter un bus (par exemple `Musique`, `SFX`, `Ambiance` ou `UI`).
2. Sélectionner le bus et ajuster son volume.
3. Régler Muet ou Solo pour isoler une catégorie de sons.
4. Choisir le bus de destination.
5. Ajouter un effet dans la chaîne, activer/désactiver l'effet et modifier ses paramètres.
6. Lire le vumètre de crête. Il indique le dernier bloc mixé, en dBFS ; ce n'est pas un LUFS meter ni un analyseur spectral.

Les commandes du panneau modifient les ressources et paramètres du véritable `AudioServer`. Elles ne constituent pas une simulation graphique.

## Sons 3D

`AudioStreamPlayer3D` utilise un `AudioStream` existant, un bus nommé, un modèle d'atténuation (distance inverse, distance inverse au carré, logarithmique ou désactivée), une distance maximale, une taille d'unité, un cône d'émission et le Doppler. `AudioListener3D` définit le point d'écoute ; en son absence, la caméra 3D courante est utilisée.

Exemple de configuration de scène :
- ajouter `AudioListener3D` comme enfant de la caméra du joueur et le rendre courant ;
- ajouter `AudioStreamPlayer3D` comme enfant d'un objet sonore ;
- lui affecter une ressource `AudioStream`, choisir `SFX` comme bus et régler `unit_size`/`max_distance` ;
- activer la boucle seulement pour un son continu.

Le calcul 3D actuel produit une sortie stéréo. Le code source indique explicitement que les zones de réverbération spatiales ne sont pas encore prises en charge. Le mixeur de bus fournit une réverbération globale par bus, ce qui n'est pas l'équivalent d'une réverbération par zone.

## Limites à connaître

- Le pipeline audio est stéréo ; pas de sortie multicanale ou binaurale/HRTF.
- Le panneau montre une crête par bloc ; il n'expose pas encore un oscilloscope, spectrogramme, mesure LUFS ou enregistrement multipiste.
- Les bus et effets existent en runtime, mais la sérialisation complète d'un layout de mixage comme ressource de projet reste à ajouter.
- Les zones de réverbération, l'occlusion acoustique, les snapshots de mixage et l'automation temporelle ne sont pas encore un pipeline complet.
- La spatialisation 3D existante ne doit pas être confondue avec une simulation acoustique de pièce.

## Tests et validation

Tester l'audio sur Windows avec un périphérique SDL2 réel. Vérifier séparément : lecture simple, pause/reprise, arrêt, changement de bus, mute/solo, routage, effets activés/désactivés et son 3D en déplaçant l'auditeur autour de la source. Vérifier aussi le comportement sans périphérique audio disponible.
