# Interface/texte, physique/navigation et animation

Ce lot poursuit uniquement les trois volets demandés du plan d'architecture.

## Interface et texte

- Ajout de `TextEdit`, contrôle multiligne basé sur `Control`, avec texte, placeholder, rendu des lignes, caret, insertion, suppression et déplacement horizontal/Home/End.
- Ajout de `RichTextLabel` : rendu UTF-8 multiligne avec retours à la ligne, wrapping, balises `[color=#RRGGBB]`, `[/color]`, `[br]`, texte brut, ajout et effacement.
- Le contrôle est enregistré dans la base de classes et les touches Home/End sont nommées dans l'InputMap.
- Des vérifications source couvrent les propriétés/effacement de TextEdit et le rendu texte riche en mode BBCode/plain. Les contrôles n'ont pas encore shaping bidi/HarfBuzz, sélection, presse-papier ou défilement.

## Physique et navigation

- Ajout d'un drapeau CCD sur le corps rigide 2D et sur son API de scène. Les corps activés utilisent le test de mouvement balayé pendant l'intégration, s'arrêtent au premier contact trouvé et retirent la composante de vitesse vers la surface.
- Ajout d'un solveur de ressort 2D au pas physique fixe, avec anchors locaux, longueur au repos, raideur et amortissement. `SpringJoint2D` relie deux bodies de même espace et libère son RID à la sortie de l'arbre.
- Le test source place un corps circulaire rapide devant un obstacle et vérifie qu'il ne passe pas au travers.
- Un autre test source étire deux bodies reliés par un ressort et vérifie leur rapprochement; il vérifie aussi le rejet d'une longueur au repos négative.
- `NavigationRegion2D`/`NavigationAgent2D` du travail antérieur restent le lien scène/navmesh : les agents calculent une vitesse souhaitée et le contrôleur physique conserve la responsabilité du déplacement.
- CCD 3D, joints pin 2D et joints 3D, formes concaves/maillages et navmesh 3D ne sont pas implémentés par ce lot. Le balayage 2D réutilise le test par sous-pas et n'est pas un solver CCD à temps d'impact analytique.

## Animation

- `AnimationPlayer` accepte des clés événementielles via `track_insert_method_key("animation", "Chemin:méthode", temps, arguments)` et les invoque au franchissement du temps, y compris sur le tour d'une animation bouclée.
- Une vérification source couvre le franchissement avant la clé et son invocation après.
- `AnimationTree`/machine à états déjà raccordés restent les briques de transition de ce moteur. Blend spaces, évaluation de pose squelettique, IK et retargeting ne sont pas ajoutés dans ce lot.

## Validation

Des sources de tests ont été ajoutées, mais aucune compilation ni exécution n'a été lancée : l'utilisateur réserve le build à Visual Studio. La compilation, l'exécution et les ajustements MSVC restent à effectuer dans son environnement.
