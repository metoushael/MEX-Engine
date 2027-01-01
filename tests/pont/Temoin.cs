// Script témoin des essais du pont (voir essais.mx). Le même existe en Lua, JavaScript et Python.
using System.Collections.Generic;
using Mex;

[Extends("Node2D")]
[Signal("fini")]
public class Temoin : NodeScript
{
	[Export] public double vitesse = 200.0;
	[Export] public string nom = "témoin";
	int compte = 0;

	public void _ready()
	{
		self.position = new Vector2(10, 20);
	}

	public void _process(double delta)
	{
		compte += 1;
		self.position = self.position + new Vector2(vitesse * delta, 0);
	}

	public double additionner(double a, double b) { return a + b; }
	public string decrire() { return self.name + ":" + (self.is_class("Node2D") ? "true" : "false") + ":" + nom; }

	public object creer_enfant()
	{
		dynamic enfant = New("Sprite2D");
		enfant.name = "Enfant";
		self.add_child(enfant);
		return enfant;
	}

	public double appeler(dynamic noeud, double valeur) { return noeud.rappel(this, valeur) * 2; }
	public void emettre(object valeur) { self.emit_signal("fini", valeur); }
	public bool action() { return Input.is_action_pressed("ui_accept"); }

	public object erreur()
	{
		string rien = null;
		return rien.Length;
	}

	public object echo(object valeur) { return valeur; }
	public object melange() { return new object[] { 1, "a", new Vector2(1, 2), new Dictionary<string, object> { { "cle", 3 } } }; }
	public int images() { return compte; }
	public double vecteur() { return (new Vector2(3, 4) * 2).Length(); }
	public string parent_nom() { return self.get_parent().name; }
	public double voisin(double valeur) { return Voisin.Tripler(valeur); }

	public object instancier(string chemin)
	{
		dynamic scene = Load(chemin).instantiate();
		self.add_child(scene);
		return scene;
	}
}
