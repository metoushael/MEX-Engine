// Script témoin des essais du pont (voir essais.mx). Le même existe en Lua, Python et C#.
class Temoin {
	static extends = "Node2D";
	static signals = ["fini"];
	static exports = { vitesse: 200.0, nom: "témoin" };

	compte = 0;

	_ready() {
		this.position = new Vector2(10, 20);
	}

	_process(delta) {
		this.compte += 1;
		this.position = this.position.add(new Vector2(this.vitesse * delta, 0));
	}

	additionner(a, b) { return a + b; }
	decrire() { return this.name + ":" + this.is_class("Node2D") + ":" + this.nom; }

	creer_enfant() {
		const enfant = Sprite2D.new();
		enfant.name = "Enfant";
		this.add_child(enfant);
		return enfant;
	}

	appeler(noeud, valeur) { return noeud.rappel(this, valeur) * 2; }
	emettre(valeur) { this.emit_signal("fini", valeur); }
	action() { return Input.is_action_pressed("ui_accept"); }

	erreur() {
		const rien = null;
		return rien.champ;
	}

	echo(valeur) { return valeur; }
	melange() { return [1, "a", new Vector2(1, 2), { cle: 3 }]; }
	images() { return this.compte; }
	vecteur() { return new Vector2(3, 4).mul(2).length(); }
	parent_nom() { return this.get_parent().name; }
	voisin(valeur) { return require("./voisin_js").tripler(valeur); }

	instancier(chemin) {
		const scene = mex.load(chemin).instantiate();
		this.add_child(scene);
		return scene;
	}
}

module.exports = Temoin;
