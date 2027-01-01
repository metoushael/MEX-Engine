# Utilisation des studios MEX

Dans l’éditeur principal, ouvrir **Affichage > Panneaux spécialisés**. Les studios restent intégrés à MEX.

## Animation Studio

Sélectionner un AnimationPlayer, AnimationTree ou Skeleton3D. La fenêtre propose un aperçu de scène, les commandes de lecture, les outils de pose et les graphes déjà présents dans MEX. Le menu ouvre aussi un nœud d’animation existant. Les modifications explicites sont enregistrées dans la scène. Les aperçus utilisent une copie.

## Motion Capture Studio

Sélectionner un Skeleton3D vide pour importer un BVH. Régler les unités avant import. L’import lit les canaux dans leur ordre déclaré et suppose des coordonnées Y vertical, main droite. Il crée les os et un clip natif dans le squelette.

Pour transférer un mouvement, sélectionner le squelette cible, choisir le squelette source, associer les os et régler les corrections locales. L’aperçu transfère la pose dans la copie de scène. Créer le nœud de retargeting pour conserver le profil dans la scène.

La capture enregistre les poses locales de l’aperçu à une fréquence cible. Démarrer, mettre en pause ou reprendre, arrêter puis enregistrer sous un nom de clip. La fréquence effective dépend des images de l’éditeur. Aucun périphérique de capture n’est connecté.

La section Édition de mouvement produit un nouveau clip à partir d’une plage, avec vitesse, inversion et lissage optionnels.

## Audio Studio

Créer un projet, ajouter des pistes puis des clips WAV, Ogg ou MP3 du projet. Régler début, entrée source et durée. Les commandes permettent aussi de couper à la tête, dupliquer et supprimer. Enregistrer en ressource .res. Les clips référencent les chemins des ressources audio.

Les pistes sont envoyées aux bus de l’AudioServer. Le volume et le pan peuvent suivre des points d’automatisation linéaires. Les snapshots mémorisent les volumes, mute et solo des bus existants. Une transition interpole les volumes, puis applique mute et solo à la fin.

Le panneau Mixeur et effets ouvre le mixeur existant. L’analyse affiche le signal master réellement produit et, lorsqu’un clip est sélectionné, la forme d’onde de sa source. La vue Spatial 3D permet de sélectionner les sources de la scène. La vue principale affiche le rayon et le cône de la source sélectionnée.

## API

- `mex::read_bvh` lit un flux dans `BVHMotion`. `bvh_native_data` produit les données de rig et de clips de Skeleton3D.
- `mex::MotionCaptureRecorder` reçoit des poses locales avec `sample`, ou via un `MotionPoseProvider`. `save_clip` crée un clip dans un squelette compatible après arrêt.
- `SkeletonRetargeter3D::transfer_pose` applique les associations et corrections locales. Le nœud conserve les réglages dans la scène.
- `AudioStudioProject` stocke pistes et snapshots. `AudioStudioTransport` soumet les clips au serveur depuis le thread principal. `AudioSnapshotTransition` interpole un rappel.
- `AudioServer::copy_monitor_samples` copie les derniers échantillons stéréo du master dans un tampon fourni par l’appelant.

## Limites

Les fonctions doivent être validées par compilation et essais interactifs. Le BVH ne convertit pas automatiquement les variantes de repères. Le retargeting travaille sur les transformations locales et ne résout pas les contraintes de contact. La capture ne possède pas de pilote matériel.

Le transport audio de l’éditeur planifie les clips à la fréquence des images. Il ne garantit pas une précision à l’échantillon. Les fichiers sont décodés en mémoire. Le spectre est une petite DFT de diagnostic. Les snapshots ne mémorisent pas les chaînes d’effets ni le routage.
