# Script témoin des essais du pont (voir essais.mx). Le même existe en Lua, JavaScript et C#.
class Temoin(Script):
    extends = "Node2D"
    signals = ["fini"]
    exports = {"vitesse": 200.0, "nom": "témoin"}

    def _ready(self):
        self.compte = 0
        self.position = Vector2(10, 20)

    def _process(self, delta):
        self.compte += 1
        self.position = self.position + Vector2(self.vitesse * delta, 0)

    def additionner(self, a, b):
        return a + b

    def decrire(self):
        return "%s:%s:%s" % (self.name, str(self.is_class("Node2D")).lower(), self.nom)

    def creer_enfant(self):
        enfant = Sprite2D.new()
        enfant.name = "Enfant"
        self.add_child(enfant)
        return enfant

    def appeler(self, noeud, valeur):
        return noeud.rappel(self, valeur) * 2

    def emettre(self, valeur):
        self.emit_signal("fini", valeur)

    def action(self):
        return Input.is_action_pressed("ui_accept")

    def erreur(self):
        rien = None
        return rien.champ

    def echo(self, valeur):
        return valeur

    def melange(self):
        return [1, "a", Vector2(1, 2), {"cle": 3}]

    def images(self):
        return self.compte

    def vecteur(self):
        return (Vector2(3, 4) * 2).length()

    def parent_nom(self):
        return self.get_parent().name

    def voisin(self, valeur):
        import voisin_py
        return voisin_py.tripler(valeur)

    def instancier(self, chemin):
        scene = mex.load(chemin).instantiate()
        self.add_child(scene)
        return scene
