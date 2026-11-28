# Guide de MexScript

MexScript est le langage de script de MEX. Il ressemble beaucoup à GDScript, le langage de
Godot : si vous connaissez l'un, vous lirez l'autre sans effort. Les fichiers portent
l'extension `.mx`.

Tous les exemples de ce guide sont des scripts complets : ils sont compilés par les essais
automatiques de MEX, vous pouvez donc les copier tels quels. La dernière page,
[Ce qui n'existe pas encore](#ce-qui-nexiste-pas-encore), liste les différences avec GDScript.

## Un script, un nœud

Un script s'attache à un nœud et lui donne un comportement. Sa première ligne dit à quel
type de nœud il s'adresse :

```gdscript
extends Sprite2D

var vitesse = 300

func _ready():
	print("Le nœud ", name, " est prêt.")

func _process(delta):
	position.x += vitesse * delta
```

- `extends Sprite2D` : le script s'attache à un `Sprite2D`, ou à un type qui en hérite. Il
  utilise ses propriétés (`position`, `name`...) et ses méthodes comme si elles étaient
  les siennes.
- Les lignes hors des fonctions déclarent des variables, des constantes, des signaux.
- Les **blocs** sont marqués par le retrait : une ligne finissant par `:` ouvre un bloc, et
  les lignes du bloc commencent par une tabulation de plus.
- `#` commence un commentaire, jusqu'à la fin de la ligne.

Pour attacher un script : clic droit sur le nœud dans le panneau Scène, puis **Attacher un
script...** Le [tutoriel](tutoriel.md) le montre pas à pas.

## Fonctions appelées par le moteur

MEX appelle ces fonctions quand elles existent dans le script. Toutes sont facultatives.

| Fonction | Moment de l'appel |
| --- | --- |
| `_init()` | À la création de l'objet, avant qu'il soit dans la scène. |
| `_ready()` | Une fois, quand le nœud et ses enfants sont entrés dans la scène. |
| `_process(delta)` | À chaque image affichée. |
| `_physics_process(delta)` | À chaque pas de physique, à rythme fixe. Les déplacements de corps physiques se font ici. |
| `_input(event)` | À chaque événement : touche, souris, manette, écran tactile. |
| `_unhandled_input(event)` | Comme `_input`, mais seulement si l'interface n'a pas utilisé l'événement. |
| `_draw()` | Quand le nœud 2D doit se dessiner. |

`delta` est le temps écoulé depuis l'appel précédent, en secondes. Multiplier un
déplacement par `delta` le rend indépendant de la vitesse de l'ordinateur.

```gdscript
extends Node2D

func _input(event):
	if event is InputEventKey and event.pressed:
		print("Touche : ", event.keycode)
	if event.is_action_pressed("ui_accept"):
		print("Validation")
```

## Variables et constantes

```gdscript
extends Node

var vie = 3
var nom: String = "Ada"
var vitesse := 2.5
const VIE_MAX = 5

func _ready():
	var bonus = 2
	vie = min(vie + bonus, VIE_MAX)
	print(nom, " a ", vie, " vies.")
```

- `var` déclare une variable. Hors d'une fonction, elle appartient au nœud et garde sa
  valeur tant qu'il existe ; dans une fonction, elle disparaît à la fin de la fonction.
- `const` déclare une valeur qui ne change pas.
- Le type est facultatif : `var nom: String = "Ada"` l'écrit, `var vitesse := 2.5` le
  déduit de la valeur. Écrire le type aide la complétion de l'éditeur de code.
- Une variable sans valeur vaut `null`.

### Variables réglables dans l'inspecteur

`@export` rend une variable visible et modifiable dans l'inspecteur du nœud. Chaque nœud
qui porte le script a alors sa propre valeur, enregistrée dans la scène.

```gdscript
extends Sprite2D

@export var vitesse: float = 260.0
@export var nom_affiche: String = "Joueur"
@export var invincible: bool = false
```

### Variables qui attendent la scène

`@onready` calcule la valeur au moment de `_ready`, quand les nœuds enfants existent :

```gdscript
extends Node2D

@onready var sprite = $Sprite
@onready var etiquette = $Interface/Score
```

## Types de valeurs

| Type | Exemples | Remarques |
| --- | --- | --- |
| `bool` | `true`, `false` | |
| `int` | `42`, `-7`, `0x1F`, `1_000` | Nombre entier. |
| `float` | `3.14`, `1e3` | Nombre à virgule. |
| `String` | `"texte"`, `'texte'` | `\n` saut de ligne, `\t` tabulation, `\"` guillemet. |
| `Vector2` | `Vector2(3, 4)` | Champs `x`, `y`. `Vector2.ZERO`, `Vector2.RIGHT`, `Vector2.UP`... |
| `Vector3` | `Vector3(1, 2, 3)` | Champs `x`, `y`, `z`. |
| `Rect2` | `Rect2(0, 0, 64, 32)` | Champs `position`, `size`. |
| `Color` | `Color(1, 0.5, 0)` | Rouge, vert, bleu, et opacité facultative, de 0 à 1. |
| `Array` | `[1, "deux", 3.0]` | Tableau. |
| `Dictionary` | `{"or": 12}` | Dictionnaire. |
| objet | un nœud, une ressource | `null` quand il n'y en a pas. |

Dans un `if`, sont **faux** : `false`, `null`, `0`, `0.0`, le texte vide, le tableau vide,
le dictionnaire vide et le vecteur nul. Tout le reste est vrai.

Conversions : `int("42")`, `float("1.5")`, `str(12)`, `bool(1)`. `typeof(v)` rend le
numéro du type et `type_string(typeof(v))` son nom.

## Opérateurs

| Opérateurs | Rôle |
| --- | --- |
| `+` `-` `*` `/` `%` | Calcul. `%` est le reste de la division entière. |
| `+=` `-=` `*=` `/=` | Calcul et affectation : `vie -= 1`. |
| `==` `!=` `<` `<=` `>` `>=` | Comparaison. |
| `and` `or` `not` | Logique. `&&`, `\|\|` et `!` sont acceptés aussi. |
| `in` | Appartenance : `2 in [1, 2]`, `"or" in sac`. |
| `is` | Test de type : `event is InputEventKey`. |
| `a if condition else b` | Valeur selon une condition. |
| `&` `\|` `^` `~` `<<` `>>` | Opérations sur les bits des entiers. |

La division de deux entiers donne un entier : `7 / 2` vaut `3`, alors que `7.0 / 2` vaut
`3.5`. `+` assemble aussi deux textes : `"a" + "b"`.

```gdscript
extends Node

func _ready():
	var points = 7
	var message = "gagné" if points >= 5 else "perdu"
	print(message, " ", points / 2, " ", points / 2.0, " ", points % 2)
```

## Conditions et boucles

```gdscript
extends Node

func _ready():
	var vie = 2
	if vie <= 0:
		print("Perdu")
	elif vie == 1:
		print("Attention")
	else:
		print("Tout va bien")

	for i in range(3):
		print("Tour ", i)

	for fruit in ["pomme", "poire"]:
		print(fruit)

	var compte = 3
	while compte > 0:
		compte -= 1
```

- `range(3)` donne 0, 1, 2 ; `range(2, 5)` donne 2, 3, 4 ; `range(0, 10, 2)` avance de 2
  en 2. `for i in 3:` est un raccourci de `for i in range(3):`.
- `for` parcourt aussi les clés d'un dictionnaire et les caractères d'un texte.
- `break` sort de la boucle, `continue` passe au tour suivant.
- `pass` ne fait rien : il remplit un bloc qui doit rester vide.

### match

`match` compare une valeur à plusieurs cas et exécute le premier qui convient. `_` convient
à tout.

```gdscript
extends Node

func decrire(valeur):
	match valeur:
		0:
			return "zéro"
		1, 2:
			return "petit"
		"texte":
			return "un texte"
		_:
			return "autre chose"

func _ready():
	print(decrire(2))
```

## Fonctions

```gdscript
extends Node

func ajouter(a, b = 10):
	return a + b

func saluer(nom: String) -> String:
	return "Bonjour " + nom

static func doubler(x):
	return x * 2

func _ready():
	print(ajouter(1), " ", ajouter(1, 2), " ", saluer("Ada"), " ", doubler(4))
```

- Un paramètre peut avoir une valeur par défaut (`b = 10`) et un type (`nom: String`).
- `-> String` annonce le type rendu ; c'est facultatif.
- Sans `return`, une fonction rend `null`.
- `static func` ne dépend pas du nœud : elle n'utilise ni ses variables ni `self`.
- `self` désigne le nœud qui porte le script.

### Fonctions sans nom

Une fonction courte s'écrit sur une ligne et se range dans une variable, ou se passe en
argument. On l'appelle avec `.call(...)`.

```gdscript
extends Node

func _ready():
	var carre = func(x): return x * x
	print(carre.call(5))
	var notes = [4, 12, 9]
	print(notes.map(func(n): return n * 2))
	print(notes.filter(func(n): return n >= 9))
```

## Textes

```gdscript
extends Node

func _ready():
	var nom = "Ada"
	var score = 12
	print("Score de " + nom + " : " + str(score))
	print("%s a %d points" % [nom, score])
	print("Temps : %.1f s" % 3.14159)
	print(nom.to_upper(), " ", nom.length(), " ", "a,b,c".split(","))
```

`%` remplit un modèle : `%s` pour n'importe quelle valeur, `%d` pour un entier, `%.1f` pour
un nombre avec un chiffre après la virgule. Avec plusieurs valeurs, donnez un tableau.

Méthodes d'un texte : `length`, `is_empty`, `to_upper`, `to_lower`, `capitalize`,
`strip_edges`, `begins_with`, `ends_with`, `contains`, `find`, `substr`, `left`, `right`,
`replace`, `split`, `repeat`, `pad_zeros`, `to_int`, `to_float`, et pour les chemins
`get_extension`, `get_file`, `get_basename`, `get_base_dir`, `path_join`.

## Tableaux et dictionnaires

```gdscript
extends Node

func _ready():
	var notes = [3, 1, 2]
	notes.append(9)
	notes.sort()
	print(notes, " ", notes.size(), " ", notes[0], " ", notes[-1], " ", 2 in notes)

	var sac = {"or": 12, "nom": "Ada"}
	sac["vie"] = 3
	sac.cle = 1
	print(sac["or"], " ", sac.has("vie"), " ", sac.get("absent", 0))
	for objet in sac:
		print(objet, " = ", sac[objet])
```

- Le premier élément d'un tableau a le rang 0 ; un rang négatif compte depuis la fin.
- `sac.cle` est un raccourci de `sac["cle"]`.
- Un dictionnaire se parcourt dans l'ordre de ses clés, pas dans l'ordre d'ajout.
- Tableaux et dictionnaires sont partagés : `var b = a` désigne le même tableau. Utilisez
  `a.duplicate()` pour une copie.

Méthodes d'un tableau : `size`, `is_empty`, `append`, `push_back`, `push_front`,
`append_array`, `pop_back`, `pop_front`, `insert`, `remove_at`, `erase`, `clear`, `has`,
`find`, `count`, `front`, `back`, `duplicate`, `resize`, `reverse`, `sort`, `sort_custom`,
`shuffle`, `pick_random`, `map`, `filter`, `any`, `all`, `reduce`, `min`, `max`, `join`,
`slice`.

Méthodes d'un dictionnaire : `size`, `is_empty`, `has`, `get`, `erase`, `clear`, `keys`,
`values`, `duplicate`, `merge`.

## Vecteurs et couleurs

```gdscript
extends Node2D

func _ready():
	var v = Vector2(3, 4)
	print(v.length(), " ", v.normalized(), " ", v * 2, " ", v + Vector2.RIGHT)
	var cible = Vector2(100, 50)
	print(position.distance_to(cible), " ", position.direction_to(cible))
	position = position.move_toward(cible, 10)
	modulate = Color(1, 0.5, 0)
```

Méthodes d'un `Vector2` : `length`, `length_squared`, `normalized`, `dot`, `cross`,
`angle`, `angle_to`, `angle_to_point`, `distance_to`, `distance_squared_to`,
`direction_to`, `rotated`, `lerp`, `slide`, `bounce`, `reflect`, `abs`, `floor`, `round`,
`sign`, `orthogonal`, `limit_length`, `move_toward`, `clamp`. `Vector3` a presque les
mêmes. Un `Rect2` a `has_point`, `intersects`, `encloses`, `merge`, `intersection`, `grow`,
`expand`, `get_center`, `get_area` ; une `Color` a `lerp`, `darkened`, `lightened`,
`to_html`.

## Accéder aux autres nœuds

```gdscript
extends Node2D

@onready var sprite = $Sprite

func _ready():
	var score = get_node("Interface/Score")
	var parent = get_parent()
	print(sprite.name, " ", score.name, " ", parent.name, " ", get_child_count())

	var etoile = Sprite2D.new()
	etoile.name = "Etoile"
	add_child(etoile)
	etoile.queue_free()
```

- `$Sprite` désigne l'enfant nommé `Sprite` ; `$Interface/Score` descend de deux niveaux.
  `get_node("...")` fait la même chose avec un texte, et `..` remonte au parent.
- `Type.new()` crée un nœud, `add_child(noeud)` l'ajoute sous le nœud courant.
- `queue_free()` supprime un nœud à la fin de l'image. Après cela,
  `is_instance_valid(noeud)` rend `false`.
- `get_tree()` donne l'arbre de la scène : `get_tree().change_scene_to_file("res://menu.scn")`,
  `get_tree().reload_current_scene()`, `get_tree().quit()`,
  `get_tree().get_nodes_in_group("ennemis")`.

Pour créer plusieurs exemplaires d'une scène enregistrée :

```gdscript
extends Node2D

var modele = load("res://balle.scn")

func lancer():
	var balle = modele.instantiate()
	balle.position = position
	get_parent().add_child(balle)
```

## Signaux

Un **signal** prévient les autres nœuds qu'il s'est passé quelque chose, sans avoir à les
connaître. Le nœud qui émet :

```gdscript
extends Area2D

signal ramassee
signal vie_changee(valeur)

func ramasser():
	ramassee.emit()
	vie_changee.emit(2)
	queue_free()
```

Le nœud qui écoute relie le signal à l'une de ses fonctions :

```gdscript
extends Node2D

var score = 0

func _ready():
	for piece in get_tree().get_nodes_in_group("pieces"):
		piece.ramassee.connect(_sur_piece_ramassee)

func _sur_piece_ramassee():
	score += 1
	print("Pièces : ", score)
```

Les nœuds de MEX ont leurs propres signaux : `pressed` pour un `Button`, `timeout` pour un
`Timer`, `body_entered` pour une `Area2D`... L'onglet **Signaux** de l'inspecteur les liste
et permet de les relier sans écrire `connect`. La page de chaque classe, dans la référence,
les donne aussi.

Attendre un moment puis agir :

```gdscript
extends Node

func _ready():
	get_tree().create_timer(1.5).timeout.connect(func(): print("1,5 seconde plus tard"))
```

## Énumérations

Une énumération donne des noms à une suite de nombres : 0, 1, 2...

```gdscript
extends Node

enum Etat { REPOS, COURSE, SAUT }

var etat = Etat.REPOS

func _ready():
	etat = Etat.SAUT
	if etat == Etat.SAUT:
		print("En l'air, état numéro ", etat)
```

## Entrées du joueur

Les **actions** se règlent dans **Projet > Paramètres du projet**, onglet **Contrôles** : une
action regroupe des touches, des boutons de manette et des axes. Le script ne connaît que
le nom de l'action.

```gdscript
extends Sprite2D

var vitesse = 300

func _process(delta):
	var direction = Input.get_vector("ui_left", "ui_right", "ui_up", "ui_down")
	position += direction * vitesse * delta
	if Input.is_action_just_pressed("ui_accept"):
		print("Action !")
```

- `Input.is_action_pressed("nom")` : l'action est tenue.
- `Input.is_action_just_pressed("nom")` : elle vient d'être enfoncée, vrai une seule image.
- `Input.get_axis("gauche", "droite")` : de -1 à 1.
- `Input.get_vector(gauche, droite, haut, bas)` : une direction, de longueur 1 au plus.

Les actions `ui_left`, `ui_right`, `ui_up`, `ui_down`, `ui_accept` et `ui_cancel` existent
dans tout projet. Le manuel détaille les [manettes](../README.md#manettes) et
l'[écran tactile](../README.md#écran-tactile).

## Fonctions intégrées

Elles s'appellent de partout, sans préfixe.

| Famille | Fonctions |
| --- | --- |
| Affichage | `print`, `prints` (avec des espaces), `printerr`, `push_error`, `push_warning`, `print_stack`, `get_stack` |
| Conversion | `str`, `int`, `float`, `bool`, `typeof`, `type_string`, `len` |
| Construction | `Vector2`, `Vector3`, `Rect2`, `Color`, `Array`, `Dictionary`, `range` |
| Ressources | `load`, `preload`, `is_instance_valid`, `tr` (traduction) |
| Arrondi | `floor`, `ceil`, `round`, `floori`, `ceili`, `roundi`, `snapped`, `snappedf` |
| Signe et bornes | `abs`, `absf`, `absi`, `sign`, `signf`, `signi`, `min`, `max`, `minf`, `maxf`, `mini`, `maxi`, `clamp`, `clampf`, `clampi` |
| Calcul | `sqrt`, `pow`, `exp`, `log`, `fmod`, `fposmod`, `posmod`, `nearest_po2` |
| Angles | `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `sinh`, `cosh`, `tanh`, `deg_to_rad`, `rad_to_deg`, `lerp_angle`, `angle_difference`, `rotate_toward` |
| Transition | `lerp`, `lerpf`, `inverse_lerp`, `remap`, `smoothstep`, `move_toward`, `ease`, `cubic_interpolate`, `bezier_interpolate`, `wrapf`, `wrapi`, `pingpong` |
| Comparaison | `is_equal_approx`, `is_zero_approx`, `is_nan`, `is_inf`, `is_finite` |
| Hasard | `randf`, `randi`, `randf_range`, `randi_range`, `randomize`, `seed` |
| Son | `db_to_linear`, `linear_to_db` |

Constantes : `PI`, `TAU` (deux fois `PI`), `INF`.

```gdscript
extends Node

func _ready():
	print(clamp(15, 0, 10), " ", lerp(0.0, 10.0, 0.5), " ", snapped(7.3, 0.5))
	print(randi_range(1, 6), " ", rad_to_deg(PI), " ", sqrt(16))
	print(JSON.stringify({"a": 1}), " ", JSON.parse_string("[1, 2]"))
```

Dans l'éditeur de code, la complétion propose ces fonctions pendant la frappe, et **F1**
sur un nom de classe ouvre sa page.

## Ce qui n'existe pas encore

MexScript n'est pas GDScript. Ces écritures de GDScript ne sont **pas** comprises :

- `await` ;
- `extends "res://autre.mx"` : un script n'hérite que d'un type de nœud du moteur ;
- les classes internes (`class Nom:`) ;
- les accesseurs `set` et `get` d'une variable ;
- `%Nom` pour désigner un nœud par un nom unique ;
- les fonctions sans nom sur plusieurs lignes ;
- l'opérateur `**` : écrivez `pow(a, b)` ;
- les textes entre triples guillemets `"""` : écrivez `\n` pour un saut de ligne.

Autres limites :

- Le compilateur s'arrête à la première erreur du script.
- Il n'y a pas de débogueur pas à pas : utilisez `print`, et `print_stack()` pour savoir
  d'où une fonction a été appelée.
- Une erreur pendant le jeu s'affiche en rouge dans la sortie, avec le fichier, la ligne et
  la fonction ; le jeu continue avec l'image suivante.
