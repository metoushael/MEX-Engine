// Une pièce qui monte et descend, écrite en C# (voir piece.lua).
// Le nom de la classe doit être celui du fichier.
using System;
using Mex;

[Extends("Sprite2D")]
public class Piece : NodeScript
{
	// Variables réglables dans l'inspecteur.
	[Export] public string langage = "C#";
	[Export] public double vitesse = 3.0;
	[Export] public double hauteur = 40.0;

	Vector2 depart;
	double temps = 0;
	int tics = 0;

	public void _ready()
	{
		depart = self.position;
		// Un minuteur créé par le script ; son signal « timeout » appelle la méthode _tic.
		dynamic minuteur = New("Timer");
		minuteur.wait_time = 0.25;
		minuteur.connect("timeout", new Callable(this, "_tic"));
		self.add_child(minuteur);
		minuteur.start();
	}

	public void _process(double delta)
	{
		temps += delta;
		double axe = Input.get_axis("gauche", "droite");
		depart = depart + new Vector2(axe * 120 * delta, 0);
		self.position = depart + new Vector2(0, Math.Sin(temps * vitesse) * hauteur);
	}

	public void _tic()
	{
		tics += 1;
		self.get_node("Nom").text = langage + " : " + tics;
		if (tics == 1)
		{
			Print(langage + " : premier tic");
		}
	}
}
