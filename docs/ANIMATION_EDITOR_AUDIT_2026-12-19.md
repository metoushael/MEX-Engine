# Audit et évolution de l'éditeur d'animation — 19 décembre 2026

## Résumé

L'archive contenait déjà deux niveaux d'édition d'animation :

- `editor/editor_animation.cpp` : dock Animation natif, déjà capable d'éditer `AnimatedSprite2D`, `AnimationPlayer` et `AnimationTree` ;
- `editor/animation/editor_animation_graph.*` : ancien panneau expérimental séparé avec nœuds de démonstration et aperçu géométrique factice. Il ne pilotait pas un `AnimationTree` de la scène ; il a été retiré de l’interface et supprimé pour éviter de présenter un faux graphe comme outil de production.

Le runtime contient déjà `AnimationPlayer`, `AnimationTree`, `AnimationStateMachine`, les blend spaces 1D/2D, le mélange de clips de `Skeleton3D`, l'IK et le retargeting. Les blend spaces sont implémentés dans `animation_state_machine.*` et non dans des fichiers séparés. Les method tracks sont implémentées dans `animation_player.*` et testées par `tests/animation/test_animation_method_tracks.cpp`.

## Changements réalisés

1. Le dock Animation reconnaît maintenant un `Skeleton3D` sélectionné dans l'arbre de scène.
2. Il affiche les clips importés depuis le modèle GLB/GLTF, la source, le nombre d'os et la hiérarchie os/parent.
3. Les commandes Play, Pause, Replay, Restaurer, vitesse et position temporelle contrôlent le vrai `Skeleton3D` sélectionné. Le mesh skinné correspondant reste rendu dans le viewport 3D de la scène ; le panneau ne dessine plus un cube de remplacement.
4. Avant l'aperçu, les poses locales des os et l'état de lecture précédent sont sauvegardés. « Restaurer » remet les poses et, si nécessaire, reprend le clip précédemment actif.
5. L’ancien panneau de graphe autonome prérempli (Idle/Walk/Run) et son cube factice ont été supprimés. Dans l’éditeur du `AnimationTree`, le glisser d’un état vers un autre prépare une transition dans les champs de création. Le développeur reste responsable du paramètre, du seuil et du fondu, puis confirme « Relier les états ». Les transitions créées sont celles du `AnimationTree` réel.

## Inventaire demandé

| Élément | État dans cette archive |
|---|---|
| `animation_tree.*` | Présent, relié à AnimationPlayer/Skeleton3D |
| `animation_node.*` | Absent comme classe/fichiers autonomes |
| `animation_state_machine.*` | Présent |
| `animation_blend_space_1d/2d.*` | Fichiers séparés absents ; classes présentes dans `animation_state_machine.*` |
| `animation_method_track.*` | Fichiers séparés absents ; fonctions présentes dans `animation_player.*` |
| `animation_curve.*` | Absent |
| `skeleton_ik_3d.*` | Présent |
| `skeleton_retargeter_3d.*` | Présent |
| `character_body_3d.*` | Absent sous ce nom ; vérifier les contrôleurs physiques existants avant toute nouvelle classe |
| `character_controller_2d/3d.*` | Absents sous ces noms |

## Limites et prochaines étapes

- Le graphe de `AnimationTree` permet maintenant de préparer une liaison par glisser-déposer, mais n'est pas encore un éditeur de graphes complet avec ports typés, zoom/pan, multi-sélection, copier/coller, undo/redo et sérialisation graphique des positions.
- Le panneau de prévisualisation utilise le vrai modèle présent dans la scène et le viewport 3D existant. Il ne fournit pas encore une scène d'aperçu isolée, une caméra/lumière dédiée ni un mode de comparaison côte à côte.
- `animation_curve.*`, les contrôleurs de personnage et les nœuds d'animation autonomes ne sont pas créés dans cette passe : leur ajout nécessite une conception et des tests runtime, pas seulement des fichiers vides.
- Le projet n'a pas pu être configuré dans cet environnement Linux : la configuration SDL2 s'arrête sur l'en-tête système `X11/extensions/Xext.h` manquant. Une compilation MSVC/Visual Studio sur l'environnement cible reste nécessaire.

Aucune affirmation de parité ou de supériorité sur Unity/Unreal n'est faite : cela nécessite des fonctionnalités, des mesures de performance, des tests de production et une validation à grande échelle.
