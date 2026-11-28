// Une pièce qui monte et descend, écrite en JavaScript (voir piece.lua).
class Piece {
	static extends = "Sprite2D";
	// Variables réglables dans l'inspecteur.
	static exports = { langage: "JavaScript", vitesse: 3.0, hauteur: 40.0 };

	temps = 0;
	tics = 0;

	_ready() {
		this.depart = this.position;
		// Un minuteur créé par le script ; son signal « timeout » appelle la méthode _tic.
		const minuteur = Timer.new();
		minuteur.wait_time = 0.25;
		minuteur.connect("timeout", new Callable(this, "_tic"));
		this.add_child(minuteur);
		minuteur.start();
	}

	_process(delta) {
		this.temps += delta;
		this.depart = this.depart.add(new Vector2(Input.get_axis("gauche", "droite") * 120 * delta, 0));
		this.position = this.depart.add(new Vector2(0, Math.sin(this.temps * this.vitesse) * this.hauteur));
	}

	_tic() {
		this.tics += 1;
		this.get_node("Nom").text = this.langage + " : " + this.tics;
		if (this.tics === 1) {
			print(this.langage + " : premier tic");
		}
	}
}

module.exports = Piece;
