# Éditeur d’animation MEX

## Ouvrir l’espace de travail

Sélectionner un nœud AnimationPlayer, AnimationTree ou Skeleton3D dans la scène. L’espace Animation s’ouvre dans une fenêtre flottante de l’éditeur MEX. Il s’agit d’une fenêtre ImGui interne à l’application.

## Aperçu et lecture

Choisir l’objet de référence dans la liste, activer au besoin son isolation et utiliser Cadrer. La vue possède une caméra indépendante, une grille et des repères d’os. La sélection d’un os dans la vue ou dans la liste permet d’éditer sa pose. Les commandes de lecture, pause, retour au début et déplacement image par image sont disponibles dans les panneaux concernés. La vitesse de prévisualisation est réglable.

L’aperçu utilise une copie de la scène. La lecture seule ne modifie pas la scène d’origine. Les commandes d’édition explicites enregistrent les données sur les nœuds d’origine. Enregistrer ensuite la scène dans MEX.

## Images clés et clips

Dans AnimationPlayer, créer ou choisir une animation, sélectionner une piste, placer la tête de lecture et ajouter une clé. Les outils de piste permettent de modifier et supprimer des clés, de copier ou coller une clé sélectionnée et de gérer les marqueurs. Les courbes de piste peuvent être configurées dans les commandes existantes.

Dans Skeleton3D, créer un clip, choisir un os et régler sa pose à l’aide des outils de déplacement, rotation et échelle. Insérer une clé au temps voulu. Les clips créés sont enregistrés avec le squelette. Les données importées restent disponibles à la lecture.

## Squelette et poids

Dans les outils du squelette, ajouter des os, régler leurs parents et leur pose de repos. La suppression concerne le dernier os et est limitée lorsque des données existantes en dépendent. Pour un maillage enfant direct du squelette, activer la peinture des poids, choisir un os puis peindre sur la surface au repos. Régler rayon, force, effacement et, si utile, l’os miroir. Les poids sont stockés sur l’instance de maillage.

## Graphes

AnimationTree propose un graphe d’états et un graphe de poses. Le graphe de poses accepte des clips et des opérations de mélange ou d’addition. Ajouter des nœuds, choisir leurs entrées et définir la sortie. Maintenir Maj pendant le glissement pour relier les nœuds. Les paramètres de poids peuvent être pilotés à l’exécution. Les cycles sont refusés. Le graphe de poses évalue les clips sur une horloge commune.

## Références de conception

- [Unity Animation window](https://docs.unity3d.com/2020.2/Documentation/Manual/animeditor-UsingAnimationEditor.html)
- [Unity Animation recording](https://docs.unity3d.com/Manual/animeditor-AnimatingAGameObject.html)
- [Unreal Animation Blueprint Editor](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-editor-in-unreal-engine)

## État et limites

Cette implémentation reste à valider dans une session interactive. Les sources ont été examinées statiquement. Aucune compilation ni exécution des tests n’a été effectuée. Les tests ajoutés couvrent notamment les graphes, les clips, les marqueurs et les données de poids.

La fenêtre est intégrée à l’application. Les graphes de poses ne proposent pas encore une bibliothèque aussi étendue que celle d’Unreal ou Unity. Les contraintes d’animation avancées, les outils de courbes avec poignées interactives et la peinture multi-maillages ne sont pas couverts intégralement. Le miroir des poids repose sur la proximité des sommets et dépend de la symétrie du maillage. La compatibilité de compilation et le comportement visuel restent à vérifier.
