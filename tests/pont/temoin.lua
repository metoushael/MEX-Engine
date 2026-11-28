-- Script témoin des essais du pont (voir essais.mx). Le même existe en JavaScript, Python et C#.
local Temoin = { extends = "Node2D", signals = { "fini" } }
Temoin.export = { vitesse = 200.0, nom = "témoin" }

function Temoin:_ready()
	self.compte = 0
	self.position = Vector2(10, 20)
end

function Temoin:_process(delta)
	self.compte = self.compte + 1
	self.position = self.position + Vector2(self.vitesse * delta, 0)
end

function Temoin:additionner(a, b) return a + b end
function Temoin:decrire() return self.name .. ":" .. tostring(self:is_class("Node2D")) .. ":" .. self.nom end

function Temoin:creer_enfant()
	local enfant = Sprite2D.new()
	enfant.name = "Enfant"
	self:add_child(enfant)
	return enfant
end

function Temoin:appeler(noeud, valeur) return noeud:rappel(self, valeur) * 2 end
function Temoin:emettre(valeur) self:emit_signal("fini", valeur) end
function Temoin:action() return Input:is_action_pressed("ui_accept") end

function Temoin:erreur()
	local rien = nil
	return rien.champ
end

function Temoin:echo(valeur) return valeur end
function Temoin:melange() return { 1, "a", Vector2(1, 2), { cle = 3 } } end
function Temoin:images() return self.compte end
function Temoin:vecteur() return (Vector2(3, 4) * 2):length() end
function Temoin:parent_nom() return self:get_parent().name end
function Temoin:voisin(valeur) return require("voisin").tripler(valeur) end

function Temoin:instancier(chemin)
	local scene = mex.load(chemin):instantiate()
	self:add_child(scene)
	return scene
end

return Temoin
