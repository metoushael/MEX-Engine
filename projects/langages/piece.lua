-- Une pièce qui monte et descend, écrite en Lua. Les trois autres fichiers (piece.js,
-- piece.py, Piece.cs) font exactement la même chose dans leur langage.
local Piece = { extends = "Sprite2D" }

-- Variables réglables dans l'inspecteur.
Piece.export = { langage = "Lua", vitesse = 3.0, hauteur = 40.0 }

function Piece:_ready()
	self.depart = self.position
	self.temps = 0
	self.tics = 0
	-- Un minuteur créé par le script ; son signal « timeout » appelle la méthode _tic.
	local minuteur = Timer.new()
	minuteur.wait_time = 0.25
	minuteur:connect("timeout", Callable(self, "_tic"))
	self:add_child(minuteur)
	minuteur:start()
end

function Piece:_process(delta)
	self.temps = self.temps + delta
	self.depart = self.depart + Vector2(Input:get_axis("gauche", "droite") * 120 * delta, 0)
	self.position = self.depart + Vector2(0, math.sin(self.temps * self.vitesse) * self.hauteur)
end

function Piece:_tic()
	self.tics = self.tics + 1
	self:get_node("Nom").text = self.langage .. " : " .. self.tics
	if self.tics == 1 then
		print(self.langage .. " : premier tic")
	end
end

return Piece
