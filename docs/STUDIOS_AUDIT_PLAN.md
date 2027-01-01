# Audit initial et plan des studios

## Architecture observée

- L’éditeur utilise ImGui, EditorNode, la sélection de nœuds et des instantanés de scène pour l’annulation. La fenêtre Animation existe déjà et dispose d’une scène de prévisualisation.
- Le rendu utilise RenderingServer3D, les transformations Node3D et la hiérarchie Node/SceneTree. Skeleton3D conserve les poses, clips et os. MeshInstance3D applique le skinning CPU.
- AnimationPlayer anime les propriétés. AnimationTree expose la machine à états, les espaces de mélange 1D/2D et le graphe de poses. Les modèles et clips glTF/GLB passent par gltf_loader.
- SkeletonRetargeter3D fournit les associations manuelles et le transfert de pose. Les outils de capture et l’import BVH ne disposent pas d’un espace dédié dans la base examinée.
- AudioServer mélange les voix PCM stéréo, route les bus vers des indices antérieurs et applique les effets existants. Le mixeur de l’éditeur expose déjà bus, niveaux, solo, mute et effets. AudioStreamPlayer3D calcule distance, direction et Doppler. Les ressources audio sont décodées en mémoire.
- Les arrangements multipistes, l’automatisation persistante, les snapshots, les zones et l’analyse spectrale ne sont pas fournis par ces interfaces.

## Plan en huit étapes

1. Réutiliser l’espace Animation et les données de scène existantes.
2. Compléter l’import des mouvements et sa conversion vers les clips natifs.
3. Réutiliser le retargeter et ajouter la capture de poses.
4. Intégrer les commandes Motion Capture dans l’éditeur.
5. Étendre le mixeur et les mesures sur les données réellement mixées.
6. Ajouter les données persistantes d’arrangement, d’automatisation et de snapshots.
7. Étendre la spatialisation, les effets et l’inspection des ressources.
8. Ajouter les tests et établir un bilan précis des validations et limites.

Ce plan distingue les capacités existantes des développements à réaliser. Le bilan de livraison indique les étapes effectivement traitées.
