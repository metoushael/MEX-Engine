# Lua, JavaScript, Python et C#

Un nœud peut recevoir un script écrit en **MexScript** (`.mx`), mais aussi en **Lua**
(`.lua`), **JavaScript** (`.js`), **Python** (`.py`) ou **C#** (`.cs`). MexScript est
intégré à MEX. Pour les quatre autres, MEX **lance les outils installés sur l'ordinateur** :
l'interpréteur Lua, Node.js, Python, le compilateur C#. MEX ne contient pas ces outils.

Le projet d'exemple `projects/langages` montre le même script écrit dans les quatre langages.

## Ce qu'il faut installer

| Langage | Outil lancé par MEX | Où le trouver |
| --- | --- | --- |
| Lua | `lua` (Lua 5.1 à 5.4) ou `luajit` | <https://www.lua.org> ; sous Windows : `winget install DEVCOM.Lua` ou LuaForWindows |
| JavaScript | Node.js 12 ou plus récent (`node`) | <https://nodejs.org> |
| Python | Python 3.6 ou plus récent (`python3`, `python` ou `py`) | <https://www.python.org> (cochez « Add python.exe to PATH ») |
| C# sous Windows | `csc.exe` du .NET Framework 4 | Fourni avec Windows 10 et 11 : rien à installer |
| C# sous Linux et macOS | Mono : `mcs` (compilateur) et `mono` | <https://www.mono-project.com> ; Debian et Ubuntu : paquet `mono-mcs` |

![Aide > Langages de script](langages.png)

**Aide > Langages de script** montre, pour chaque langage, l'outil trouvé et sa version, ou
ce qui manque. Après une installation, appuyez sur **Rechercher à nouveau** : il n'est pas
nécessaire de relancer MEX.

MEX cherche chaque outil dans cet ordre :

1. la variable d'environnement `MEX_LUA`, `MEX_NODE`, `MEX_PYTHON`, `MEX_CSC` ou `MEX_MONO` ;
2. l'emplacement saisi dans **Aide > Langages de script** (enregistré dans le fichier
   `outils.cfg` du dossier de réglages de MEX) ;
3. les dossiers du `PATH` ;
4. sous Windows, les dossiers d'installation habituels (`Program Files`, le dossier
   `Microsoft.NET` de Windows, les programmes de l'utilisateur pour Python).

Si l'outil manque, le script ne s'exécute pas : le nœud reste dans la scène, le jeu continue,
et la sortie dit quel outil installer. Ce message n'apparaît qu'une fois par script.

## Créer un script

- Clic droit sur un nœud > **Attacher un script...** : donnez au fichier l'extension du
  langage voulu (`joueur.lua`, `joueur.js`, `joueur.py`, `Joueur.cs`). Sans extension, MEX
  crée un script MexScript.
- Dans le panneau **Fichiers**, **Nouveau script** fait de même, et l'on peut glisser un
  fichier `.lua`, `.js`, `.py` ou `.cs` sur un nœud.

Le fichier créé contient un modèle prêt à fonctionner. Les variables exportées apparaissent
dans l'inspecteur, sous **Variables du script**, comme celles d'un script MexScript.

À chaque **enregistrement**, MEX fait charger le script par l'outil du langage ; une erreur
de syntaxe est soulignée dans l'éditeur de code, avec sa ligne. En C#, tous les fichiers
`.cs` du projet sont compilés ensemble : une erreur dans un autre fichier est signalée aussi.
Il n'y a pas de vérification pendant la saisie pour ces langages.

## Le même script dans les quatre langages

Une image qui monte et descend, avec deux variables réglables dans l'inspecteur.

### Lua

```lua
local Piece = { extends = "Sprite2D" }

-- Variables réglables dans l'inspecteur.
Piece.export = { vitesse = 3.0, hauteur = 40.0 }

function Piece:_ready()
	self.depart = self.position
	self.temps = 0
end

function Piece:_process(delta)
	self.temps = self.temps + delta
	self.position = self.depart + Vector2(0, math.sin(self.temps * self.vitesse) * self.hauteur)
end

return Piece
```

Le script est une table : `extends` nomme la classe du nœud, `export` les variables
réglables, `signals` les signaux (`signals = { "touche" }`). Le fichier se termine par
`return` suivi de cette table. Les méthodes s'appellent avec deux-points : `self:add_child(n)`,
`Input:is_action_pressed("sauter")`.

### JavaScript

```js
class Piece {
	static extends = "Sprite2D";
	// Variables réglables dans l'inspecteur.
	static exports = { vitesse: 3.0, hauteur: 40.0 };

	temps = 0;

	_ready() {
		this.depart = this.position;
	}

	_process(delta) {
		this.temps += delta;
		this.position = this.depart.add(new Vector2(0, Math.sin(this.temps * this.vitesse) * this.hauteur));
	}
}

module.exports = Piece;
```

Le script est une classe, donnée à `module.exports` à la fin du fichier. `static signals =
["touche"]` déclare des signaux. JavaScript n'a pas d'opérateurs sur les objets : les
vecteurs se calculent avec `add`, `sub`, `mul`, `div`.

### Python

```python
import math


class Piece(Script):
    extends = "Sprite2D"
    # Variables réglables dans l'inspecteur.
    exports = {"vitesse": 3.0, "hauteur": 40.0}

    def _ready(self):
        self.depart = self.position
        self.temps = 0.0

    def _process(self, delta):
        self.temps += delta
        self.position = self.depart + Vector2(0, math.sin(self.temps * self.vitesse) * self.hauteur)
```

Le script est une classe qui hérite de `Script`. `signals = ["touche"]` déclare des signaux.

### C#

```csharp
using System;
using Mex;

[Extends("Sprite2D")]
public class Piece : NodeScript
{
	// Variables réglables dans l'inspecteur.
	[Export] public double vitesse = 3.0;
	[Export] public double hauteur = 40.0;

	Vector2 depart;
	double temps = 0;

	public void _ready()
	{
		depart = self.position;
	}

	public void _process(double delta)
	{
		temps += delta;
		self.position = depart + new Vector2(0, Math.Sin(temps * vitesse) * hauteur);
	}
}
```

La classe porte **le nom du fichier** (`Piece.cs` contient `public class Piece`) et hérite de
`NodeScript`. `[Signal("touche")]` au-dessus de la classe déclare un signal. `self` donne le
nœud : ses propriétés et ses méthodes s'écrivent comme en MexScript (`self.position`,
`self.add_child(n)`). Les fonctions que MEX appelle (`_ready`, `_process`...) sont `public`.

Sous Windows, le compilateur fourni avec le système accepte **C# 5** : pas de `$"..."`, pas
de `?.`, pas de `nameof`, pas de membres `=>`. Mono accepte des versions plus récentes ; un
projet qui doit se compiler partout s'en tient à C# 5.

## Ce que le script peut faire

Les fonctions appelées par le moteur sont celles de MexScript : `_ready`, `_process(delta)`,
`_physics_process(delta)`, `_input(event)`, `_exit_tree`, et les autres. La
[référence des classes](classe:Node) vaut pour tous les langages : mêmes propriétés, mêmes
méthodes, mêmes signaux.

| | Lua | JavaScript | Python | C# |
| --- | --- | --- | --- | --- |
| Écrire dans la sortie | `print("a", 1)` | `print("a", 1)` ou `console.log` | `print("a", 1)` | `Print("a", 1)` |
| Propriété du nœud | `self.position` | `this.position` | `self.position` | `self.position` |
| Méthode du nœud | `self:add_child(n)` | `this.add_child(n)` | `self.add_child(n)` | `self.add_child(n)` |
| Autre nœud | `self:get_node("Nom")` | `this.get_node("Nom")` | `self.get_node("Nom")` | `self.get_node("Nom")` |
| Créer un nœud | `Sprite2D.new()` | `Sprite2D.new()` | `Sprite2D.new()` | `New("Sprite2D")` |
| Charger une ressource | `mex.load("res://a.scn")` | `mex.load("res://a.scn")` | `mex.load("res://a.scn")` | `Load("res://a.scn")` |
| Entrées | `Input:is_action_pressed("x")` | `Input.is_action_pressed("x")` | `Input.is_action_pressed("x")` | `Input.is_action_pressed("x")` |
| Vecteur | `Vector2(1, 2)` | `new Vector2(1, 2)` | `Vector2(1, 2)` | `new Vector2(1, 2)` |
| Relier un signal | `n:connect("timeout", Callable(self, "_tic"))` | `n.connect("timeout", new Callable(this, "_tic"))` | `n.connect("timeout", Callable(self, "_tic"))` | `n.connect("timeout", new Callable(this, "_tic"))` |
| Émettre un signal | `self:emit_signal("touche", 3)` | `this.emit_signal("touche", 3)` | `self.emit_signal("touche", 3)` | `self.emit_signal("touche", 3)` |
| Le nœud existe-t-il encore ? | `mex.is_valid(n)` | `mex.is_valid(n)` | `mex.is_valid(n)` | `IsValid(n)` |

**Types.** `Vector2`, `Vector3`, `Color` et `Rect2` existent dans chaque langage, avec les
calculs courants (`length`, `normalized`, `dot`, `distance_to`, `lerp`, `rotated` ; en C# :
`Length()`, `Dot()`, `DistanceTo()`...). Nombres, textes, booléens, listes et dictionnaires
passent d'un côté à l'autre dans le type habituel du langage. Un nœud ou une ressource reçu
de MEX est un objet dont on lit les propriétés et appelle les méthodes.

**Variables exportées.** Leur type est celui de la valeur de départ : nombre, texte,
booléen, `Vector2`, `Vector3`, `Color`.

**Chargements automatiques et objets du moteur.** `Input`, `Engine` et les chargements
automatiques du projet sont des noms globaux en Lua, JavaScript et Python ; en C#,
`Global("Partie")`. Un chargement automatique peut lui-même être un script `.lua`, `.js`,
`.py` ou `.cs` (**Projet > Paramètres du projet**).

**Entre scripts.** Un script en appelle un autre par ses méthodes, quel que soit le langage
de chacun : `self.get_node("Porte").ouvrir()`. De l'extérieur, un script ne montre que ses
**méthodes** et ses **variables exportées**. Une variable ordinaire (`self.temps` dans les
exemples ci-dessus) reste privée : pour la lire d'un autre script, exportez-la ou écrivez
une méthode qui la renvoie.

**Autres fichiers du projet.** Un script peut charger un fichier voisin : `require("outils")`
en Lua, `require("./outils")` en JavaScript, `import outils` en Python. En C#, toutes les
classes de tous les fichiers `.cs` du projet se voient. Un fichier qui ne contient pas de
script de nœud (un module de fonctions) n'est pas signalé comme une erreur.

**Bibliothèques.** Le script s'exécute dans le vrai Lua, Node.js ou Python de l'ordinateur :
les modules installés pour cet outil (paquets `pip`, modules `npm` placés dans le projet,
bibliothèques .NET) sont utilisables. Ils doivent alors être présents aussi chez le joueur.

## Erreurs

Une erreur pendant le jeu est écrite dans la sortie avec le fichier et la ligne
(`res://joueur.lua:31: ...`), puis le jeu continue. Un script qui ne répond plus (boucle sans
fin) est arrêté au bout de dix secondes ; les scripts de ce langage cessent alors de
s'exécuter jusqu'au prochain lancement du jeu. La variable d'environnement `MEX_PONT_DELAI`
change ce délai, en millisecondes.

Le script modifié est pris en compte au **prochain lancement** du jeu, pas pendant qu'il
tourne.

## Exporter un jeu

Un jeu exporté fonctionne comme dans l'éditeur : il lance les outils installés sur
l'ordinateur **du joueur**. Ils ne sont pas dans le jeu.

- **Windows** : un jeu en C# n'a besoin de rien (le .NET Framework est fourni avec Windows
  10 et 11). Lua, Node.js ou Python doivent être installés chez le joueur.
- **Linux et macOS** : Lua, Node.js, Python 3 ou Mono (`mcs` et `mono`) doivent être
  installés, selon les langages employés.
- **Web** : un navigateur ne peut pas lancer ces outils. Les scripts `.lua`, `.js`, `.py`
  et `.cs` ne s'exécutent pas dans un jeu exporté pour le web ; seul MexScript y fonctionne.

L'export rappelle ce dont le joueur aura besoin. Le texte des scripts est dans l'archive du
jeu ; au lancement, le jeu en place une copie dans son dossier de réglages, où les
programmes en C# sont compilés (une fois, puis de nouveau quand les scripts ont changé).

Pour un jeu à distribuer sans rien demander au joueur, MexScript reste le bon choix.

## Limites

- **Vitesse.** Chaque appel entre MEX et le script traverse un échange avec un autre
  programme. Sur la machine d'essai, un script qui lit et écrit la position de son nœud à
  chaque image coûte environ 0,065 ms par image : une vingtaine de scripts ne se remarquent
  pas, deux cents ne tiennent plus soixante images par seconde. Faites les calculs dans le
  script et limitez les lectures et écritures de propriétés du moteur ; pour des centaines
  d'objets, employez MexScript.
- Pas de complétion d'après les classes de MEX, pas de vérification pendant la saisie, pas
  de débogueur pour ces langages. L'éditeur les colore et les vérifie à l'enregistrement.
- La vérification à l'enregistrement **exécute** le code placé hors des fonctions (c'est
  ainsi que ces langages chargent un fichier) : n'y mettez pas d'action durable.
- En C#, les membres de MEX passent par `dynamic` : une faute dans un nom de propriété ou
  de méthode du moteur n'apparaît qu'à l'exécution.
- Pas de `await` sur un signal, pas de `@onready` : reliez les signaux avec `connect` et
  cherchez les nœuds dans `_ready`.
- Pas de TypeScript, pas de modules ES (`import ... from`) pour le fichier du script : le
  script JavaScript est un module CommonJS (`require`, `module.exports`).
