# Tutoriel : votre premier jeu

Ce tutoriel dure une dizaine de minutes. À la fin, vous aurez créé un projet, posé un
personnage dans une scène, écrit un script de six lignes et déplacé le personnage au clavier.

Rien n'est à télécharger en plus : l'image utilisée est l'icône que MEX met dans chaque
nouveau projet.

## 1. Créer le projet

Lancez MEX. La première fenêtre est le **gestionnaire de projets** : elle liste vos projets
et les exemples fournis avec MEX.

![Le gestionnaire de projets](tutoriel/01_gestionnaire.png)

1. Cliquez sur **Créer**, en haut à gauche.
2. Dans **Nom du projet**, écrivez `Premier jeu`.
3. Dans **Emplacement**, laissez le dossier proposé ou choisissez-en un avec **Parcourir**.
   Le projet aura son propre dossier, dont le chemin est rappelé juste en dessous.
4. Sous **Modèle de départ**, choisissez **Jeu 2D**.
5. Cliquez sur **Créer et ouvrir**.

![La fenêtre « Créer un projet », modèle Jeu 2D choisi](tutoriel/02_creer.png)

## 2. Découvrir l'éditeur

L'éditeur s'ouvre sur la scène que le modèle a préparée.

![L'éditeur juste après la création du projet](tutoriel/03_editeur.png)

- À gauche, le panneau **Scène** montre les nœuds de la scène. Un jeu MEX est un arbre de
  **nœuds** : ici `Principale` contient une caméra et une couche d'interface avec un titre.
- Sous lui, le panneau **Fichiers** montre le dossier du projet : `icon.png` et la scène
  `principale.scn`.
- Au centre, la **vue 2D**. Le rectangle bleu est l'écran du jeu.
- À droite, l'**inspecteur** montre les propriétés du nœud sélectionné.
- En bas, la **sortie** affiche les messages et les erreurs.

Dans la vue 2D, la molette zoome et le bouton du milieu de la souris déplace la vue.

## 3. Ajouter le personnage

Le personnage sera un `Sprite2D`, le nœud qui affiche une image.

1. Dans le panneau **Fichiers**, attrapez `icon.png` avec le bouton gauche de la souris.
2. Faites-le glisser jusqu'au milieu de la vue 2D, puis relâchez.

MEX crée un nœud `Sprite2D` qui affiche cette image, à l'endroit où vous l'avez lâchée.
Le nouveau nœud est sélectionné : l'inspecteur montre ses propriétés.

3. Tout en haut de l'inspecteur, remplacez son nom par `Joueur` et validez avec Entrée.
4. Enregistrez la scène avec **Ctrl+S**.

![Le nœud Joueur posé au milieu de l'écran du jeu](tutoriel/04_joueur.png)

Pour déplacer le personnage plus tard, faites-le glisser dans la vue, ou changez
**Position** dans l'inspecteur.

## 4. Écrire le script

Un **script** donne un comportement à un nœud. Celui-ci déplacera le joueur avec les
flèches du clavier.

1. Dans le panneau **Scène**, cliquez sur `Joueur` avec le bouton droit.
2. Choisissez **Attacher un script...**
3. MEX propose le nom `res://joueur.mx`. Cliquez sur **Valider**.

![La fenêtre « Attacher un script »](tutoriel/05_attacher.png)

L'éditeur de code s'ouvre sur un modèle de script. Remplacez tout son contenu par ceci :

```gdscript
extends Sprite2D

# Vitesse du joueur, en pixels par seconde.
var vitesse = 300

# Appelée à chaque image ; delta est le temps écoulé depuis l'image précédente.
func _process(delta):
	var direction = Input.get_vector("ui_left", "ui_right", "ui_up", "ui_down")
	position += direction * vitesse * delta
```

Dans la documentation intégrée, passez la souris sur le bloc : un bouton apparaît en haut
à droite pour copier le code. Les lignes sous `func` commencent par une tabulation : c'est
ce retrait qui dit qu'elles appartiennent à la fonction.

![Le script du joueur dans l'éditeur de code](tutoriel/06_script.png)

Ce que fait le script :

- `extends Sprite2D` : le script s'attache à un nœud `Sprite2D` et peut utiliser ses
  propriétés, dont `position`.
- `var vitesse = 300` : une variable, que vous pouvez changer.
- `func _process(delta):` : MEX appelle cette fonction à chaque image.
- `Input.get_vector(...)` : donne la direction demandée par le joueur. Les actions
  `ui_left`, `ui_right`, `ui_up` et `ui_down` existent dans tout projet : ce sont les
  flèches du clavier, la croix et le stick gauche d'une manette.
- `position += direction * vitesse * delta` : avance le joueur. Multiplier par `delta`
  donne la même vitesse sur un ordinateur lent et sur un ordinateur rapide.

En bas de l'éditeur de code, **Aucun problème** doit être affiché. Sinon, la ligne fautive
est soulignée et l'ampoule dans la marge propose une correction.

Enregistrez avec **Ctrl+S**.

## 5. Lancer le jeu

Appuyez sur **F5**, ou cliquez sur le triangle vert en haut à droite.

Le jeu démarre dans l'onglet **Jeu**. Cliquez une fois dans l'image du jeu pour lui donner
le clavier, puis déplacez le personnage avec les flèches.

![Le jeu en cours : le personnage a été déplacé avec les flèches](tutoriel/07_jeu.png)

**F8**, ou le bouton **Arrêter**, arrête le jeu. Si un message rouge apparaît dans la
sortie, il donne le fichier et le numéro de la ligne en cause.

## 6. Aller plus loin

**Ajouter d'autres nœuds.** Sélectionnez le nœud qui sera le parent, cliquez sur
**Nœud** en haut du panneau Scène, tapez quelques lettres du type voulu (`label`,
`sprite`, `camera`...) et validez avec Entrée ou **Créer**.

![La fenêtre « Créer un nœud », filtrée sur « label »](tutoriel/08_noeud.png)

**Changer la vitesse sans ouvrir le script.** Remplacez la ligne `var vitesse = 300` par
`@export var vitesse = 300` : la vitesse apparaît alors dans l'inspecteur du joueur, sous
**Variables du script**.

**Lire la suite.**

- Le [guide de MexScript](mexscript.md) présente le langage en entier.
- Le manuel détaille [l'éditeur](../README.md#léditeur), les
  [manettes](../README.md#manettes), l'[animation](../README.md#animation) et
  l'[export du jeu](../README.md#exporter-un-jeu).
- Les projets d'exemple `Plateforme` et `Démo 3D`, dans le gestionnaire de projets,
  montrent un jeu complet en 2D et une scène en 3D.
- **F1** sur un nom de classe dans un script ouvre sa page dans la référence des classes.
