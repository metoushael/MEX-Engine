# Une pièce qui monte et descend, écrite en Python (voir piece.lua).
import math


class Piece(Script):
    extends = "Sprite2D"
    # Variables réglables dans l'inspecteur.
    exports = {"langage": "Python", "vitesse": 3.0, "hauteur": 40.0}

    def _ready(self):
        self.depart = self.position
        self.temps = 0.0
        self.tics = 0
        # Un minuteur créé par le script ; son signal « timeout » appelle la méthode _tic.
        minuteur = Timer.new()
        minuteur.wait_time = 0.25
        minuteur.connect("timeout", Callable(self, "_tic"))
        self.add_child(minuteur)
        minuteur.start()

    def _process(self, delta):
        self.temps += delta
        self.depart = self.depart + Vector2(Input.get_axis("gauche", "droite") * 120 * delta, 0)
        self.position = self.depart + Vector2(0, math.sin(self.temps * self.vitesse) * self.hauteur)

    def _tic(self):
        self.tics += 1
        self.get_node("Nom").text = "%s : %d" % (self.langage, self.tics)
        if self.tics == 1:
            print(self.langage, ": premier tic")
