# AnimationTree

`AnimationTree` raccorde `AnimationStateMachine` à `AnimationPlayer`. Ajoutez
des états dont les noms correspondent aux clips, déclarez les transitions et
leurs paramètres, puis placez le nœud sous l'AnimationPlayer (chemin par défaut
`..`). À chaque notification de traitement, les transitions sont évaluées et
le clip entrant est lancé avec le fondu configuré.

Le nœud expose aussi `advance(delta)` pour les essais déterministes et les
outils qui pilotent explicitement la mise à jour. Cette première intégration
prend en charge les transitions conditionnelles et les fondus de clip ; elle
ne mélange pas simultanément deux poses et ne fournit pas encore de graphe
visuel, blend spaces raccordés au squelette, pistes de méthode ou IK.
