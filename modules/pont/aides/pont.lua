-- Pont entre MEX et Lua : ce fichier est lancé par MEX avec le Lua installé sur l'ordinateur.
-- Il charge les scripts .lua du jeu et échange avec MEX des lignes JSON sur l'entrée et la
-- sortie standard. Compatible Lua 5.1 à 5.4 et LuaJIT. Ne pas modifier : MEX le réécrit.
local unpack = table.unpack or unpack
local floor, huge = math.floor, math.huge
local mtype = math.type
local lua51 = (_VERSION == "Lua 5.1")

if arg and arg[1] == "--version" then
	io.write("mex-pont lua ", (jit and jit.version) or _VERSION, "\n")
	os.exit(0)
end

-- Types de valeurs -----------------------------------------------------------------------
local Vector2, Vector3, Color, Rect2 = {}, {}, {}, {}
local CallableMT, SignalMT, ClassMT, ArgsMT = {}, {}, {}, {}

local function vec2(x, y) return setmetatable({ x = x or 0, y = y or 0 }, Vector2) end
local function vec3(x, y, z) return setmetatable({ x = x or 0, y = y or 0, z = z or 0 }, Vector3) end
local function color(r, g, b, a) return setmetatable({ r = r or 0, g = g or 0, b = b or 0, a = a or 1 }, Color) end
local function rect2(x, y, w, h)
	if type(x) == "table" then return setmetatable({ position = vec2(x.x, x.y), size = vec2(y.x, y.y) }, Rect2) end
	return setmetatable({ position = vec2(x, y), size = vec2(w, h) }, Rect2)
end

Vector2.__index = Vector2
Vector2.__add = function(a, b) return vec2(a.x + b.x, a.y + b.y) end
Vector2.__sub = function(a, b) return vec2(a.x - b.x, a.y - b.y) end
Vector2.__mul = function(a, b)
	if type(a) == "number" then return vec2(a * b.x, a * b.y) end
	if type(b) == "number" then return vec2(a.x * b, a.y * b) end
	return vec2(a.x * b.x, a.y * b.y)
end
Vector2.__div = function(a, b)
	if type(b) == "number" then return vec2(a.x / b, a.y / b) end
	return vec2(a.x / b.x, a.y / b.y)
end
Vector2.__unm = function(a) return vec2(-a.x, -a.y) end
Vector2.__eq = function(a, b) return a.x == b.x and a.y == b.y end
Vector2.__tostring = function(a) return "(" .. a.x .. ", " .. a.y .. ")" end
function Vector2:length() return math.sqrt(self.x * self.x + self.y * self.y) end
function Vector2:length_squared() return self.x * self.x + self.y * self.y end
function Vector2:normalized()
	local l = self:length()
	if l == 0 then return vec2(0, 0) end
	return vec2(self.x / l, self.y / l)
end
function Vector2:dot(b) return self.x * b.x + self.y * b.y end
function Vector2:distance_to(b) return (b - self):length() end
function Vector2:direction_to(b) return (b - self):normalized() end
function Vector2:lerp(b, t) return vec2(self.x + (b.x - self.x) * t, self.y + (b.y - self.y) * t) end
function Vector2:angle() return math.atan2 and math.atan2(self.y, self.x) or math.atan(self.y, self.x) end
function Vector2:rotated(angle)
	local c, s = math.cos(angle), math.sin(angle)
	return vec2(self.x * c - self.y * s, self.x * s + self.y * c)
end

Vector3.__index = Vector3
Vector3.__add = function(a, b) return vec3(a.x + b.x, a.y + b.y, a.z + b.z) end
Vector3.__sub = function(a, b) return vec3(a.x - b.x, a.y - b.y, a.z - b.z) end
Vector3.__mul = function(a, b)
	if type(a) == "number" then return vec3(a * b.x, a * b.y, a * b.z) end
	if type(b) == "number" then return vec3(a.x * b, a.y * b, a.z * b) end
	return vec3(a.x * b.x, a.y * b.y, a.z * b.z)
end
Vector3.__div = function(a, b)
	if type(b) == "number" then return vec3(a.x / b, a.y / b, a.z / b) end
	return vec3(a.x / b.x, a.y / b.y, a.z / b.z)
end
Vector3.__unm = function(a) return vec3(-a.x, -a.y, -a.z) end
Vector3.__eq = function(a, b) return a.x == b.x and a.y == b.y and a.z == b.z end
Vector3.__tostring = function(a) return "(" .. a.x .. ", " .. a.y .. ", " .. a.z .. ")" end
function Vector3:length() return math.sqrt(self.x * self.x + self.y * self.y + self.z * self.z) end
function Vector3:length_squared() return self.x * self.x + self.y * self.y + self.z * self.z end
function Vector3:normalized()
	local l = self:length()
	if l == 0 then return vec3(0, 0, 0) end
	return vec3(self.x / l, self.y / l, self.z / l)
end
function Vector3:dot(b) return self.x * b.x + self.y * b.y + self.z * b.z end
function Vector3:cross(b) return vec3(self.y * b.z - self.z * b.y, self.z * b.x - self.x * b.z, self.x * b.y - self.y * b.x) end
function Vector3:distance_to(b) return (b - self):length() end
function Vector3:lerp(b, t) return vec3(self.x + (b.x - self.x) * t, self.y + (b.y - self.y) * t, self.z + (b.z - self.z) * t) end

Color.__index = Color
Color.__eq = function(a, b) return a.r == b.r and a.g == b.g and a.b == b.b and a.a == b.a end
Color.__tostring = function(a) return "(" .. a.r .. ", " .. a.g .. ", " .. a.b .. ", " .. a.a .. ")" end
function Color:lerp(b, t) return color(self.r + (b.r - self.r) * t, self.g + (b.g - self.g) * t, self.b + (b.b - self.b) * t, self.a + (b.a - self.a) * t) end

Rect2.__index = Rect2
Rect2.__tostring = function(a) return "[" .. tostring(a.position) .. ", " .. tostring(a.size) .. "]" end
function Rect2:has_point(p)
	return p.x >= self.position.x and p.y >= self.position.y and p.x < self.position.x + self.size.x and p.y < self.position.y + self.size.y
end

-- JSON -----------------------------------------------------------------------------------
local Obj = {} -- métatable des objets de MEX vus depuis Lua
local instances = {} -- identifiant -> instance de script
local proxies = setmetatable({}, { __mode = "v" }) -- identifiant -> objet déjà vu
local array_sizes = setmetatable({}, { __mode = "k" }) -- tableau décodé -> taille (avec ses nil)

local escapes = { ['"'] = '\\"', ["\\"] = "\\\\", ["\n"] = "\\n", ["\r"] = "\\r", ["\t"] = "\\t" }
local function encode_string(s)
	return '"' .. (s:gsub('[%c"\\]', function(c) return escapes[c] or string.format("\\u%04x", c:byte()) end)) .. '"'
end

local function encode_number(v)
	if v ~= v or v == huge or v == -huge then return "0" end
	if mtype then
		if mtype(v) == "integer" then return string.format("%d", v) end
		local s = string.format("%.17g", v)
		if not s:find("[%.eE]") then s = s .. ".0" end
		return s
	end
	if v == floor(v) and v > -1e15 and v < 1e15 then return string.format("%d", v) end
	return string.format("%.17g", v)
end

local encode
local function encode_list(t, n, out)
	out[#out + 1] = "["
	for i = 1, n do
		if i > 1 then out[#out + 1] = "," end
		encode(t[i], out)
	end
	out[#out + 1] = "]"
end

encode = function(v, out)
	local tv = type(v)
	if tv == "nil" then out[#out + 1] = "null"
	elseif tv == "boolean" then out[#out + 1] = v and "true" or "false"
	elseif tv == "number" then out[#out + 1] = encode_number(v)
	elseif tv == "string" then out[#out + 1] = encode_string(v)
	elseif tv == "table" then
		local mt = getmetatable(v)
		local id = rawget(v, "__id")
		if id then out[#out + 1] = '{"_o":[' .. encode_number(id) .. "]}"
		elseif mt == Vector2 then out[#out + 1] = '{"_v2":[' .. encode_number(v.x) .. "," .. encode_number(v.y) .. "]}"
		elseif mt == Vector3 then out[#out + 1] = '{"_v3":[' .. encode_number(v.x) .. "," .. encode_number(v.y) .. "," .. encode_number(v.z) .. "]}"
		elseif mt == Color then out[#out + 1] = '{"_c":[' .. encode_number(v.r) .. "," .. encode_number(v.g) .. "," .. encode_number(v.b) .. "," .. encode_number(v.a) .. "]}"
		elseif mt == Rect2 then out[#out + 1] = '{"_r2":[' .. encode_number(v.position.x) .. "," .. encode_number(v.position.y) .. "," .. encode_number(v.size.x) .. "," .. encode_number(v.size.y) .. "]}"
		elseif mt == CallableMT then out[#out + 1] = '{"_f":[' .. encode_number(v.id) .. "," .. encode_string(v.method) .. "]}"
		elseif mt == SignalMT then out[#out + 1] = '{"_s":[' .. encode_number(v.id) .. "," .. encode_string(v.name) .. "]}"
		elseif mt == ClassMT then out[#out + 1] = encode_string(v.name)
		elseif mt == ArgsMT then encode_list(v, v.n, out)
		elseif #v > 0 or next(v) == nil then encode_list(v, #v, out)
		else
			out[#out + 1] = "{"
			local first = true
			for k, item in pairs(v) do
				if not first then out[#out + 1] = "," end
				first = false
				out[#out + 1] = encode_string(tostring(k))
				out[#out + 1] = ":"
				encode(item, out)
			end
			out[#out + 1] = "}"
		end
	else
		out[#out + 1] = encode_string("<" .. tv .. ">") -- fonction, coroutine : pas transmissible
	end
end

local wrap -- définie plus bas

local function utf8_char(code)
	if code < 0x80 then return string.char(code) end
	if code < 0x800 then return string.char(0xC0 + floor(code / 64), 0x80 + code % 64) end
	if code < 0x10000 then return string.char(0xE0 + floor(code / 4096), 0x80 + floor(code / 64) % 64, 0x80 + code % 64) end
	return string.char(0xF0 + floor(code / 262144), 0x80 + floor(code / 4096) % 64, 0x80 + floor(code / 64) % 64, 0x80 + code % 64)
end

local unescapes = { b = "\b", f = "\f", n = "\n", r = "\r", t = "\t" }
local function decode_string(text, pos) -- pos : juste après le guillemet ouvrant
	local stop = text:find('["\\]', pos)
	if text:sub(stop, stop) == '"' then return text:sub(pos, stop - 1), stop + 1 end
	local parts = {}
	while true do
		parts[#parts + 1] = text:sub(pos, stop - 1)
		if text:sub(stop, stop) == '"' then return table.concat(parts), stop + 1 end
		local c = text:sub(stop + 1, stop + 1)
		if c == "u" then
			local code = tonumber(text:sub(stop + 2, stop + 5), 16)
			pos = stop + 6
			if code >= 0xD800 and code < 0xDC00 and text:sub(pos, pos + 1) == "\\u" then
				local low = tonumber(text:sub(pos + 2, pos + 5), 16)
				code = 0x10000 + (code - 0xD800) * 1024 + (low - 0xDC00)
				pos = pos + 6
			end
			parts[#parts + 1] = utf8_char(code)
		else
			parts[#parts + 1] = unescapes[c] or c
			pos = stop + 2
		end
		stop = text:find('["\\]', pos)
	end
end

local decode_value
local function tagged(t)
	local v = t._v2
	if v then return vec2(v[1], v[2]) end
	v = t._o
	if v then return wrap(v[1], v[2], v[3]) end
	v = t._v3
	if v then return vec3(v[1], v[2], v[3]) end
	v = t._c
	if v then return color(v[1], v[2], v[3], v[4]) end
	v = t._r2
	if v then return rect2(v[1], v[2], v[3], v[4]) end
	v = t._f
	if v then return setmetatable({ id = v[1], method = v[2] }, CallableMT) end
	v = t._s
	if v then return setmetatable({ id = v[1], name = v[2] }, SignalMT) end
	v = t._k
	if v then return setmetatable({ name = v }, ClassMT) end
	return t
end

decode_value = function(text, pos)
	pos = text:find("%S", pos)
	local c = text:sub(pos, pos)
	if c == '"' then return decode_string(text, pos + 1) end
	if c == "{" then
		local t = {}
		pos = text:find("%S", pos + 1)
		if text:sub(pos, pos) == "}" then return t, pos + 1 end
		while true do
			local key
			key, pos = decode_string(text, text:find('"', pos, true) + 1)
			pos = text:find(":", pos, true) + 1
			t[key], pos = decode_value(text, pos)
			pos = text:find("%S", pos)
			if text:sub(pos, pos) == "}" then return tagged(t), pos + 1 end
			pos = pos + 1
		end
	end
	if c == "[" then
		local t, n = {}, 0
		pos = text:find("%S", pos + 1)
		if text:sub(pos, pos) == "]" then
			array_sizes[t] = 0
			return t, pos + 1
		end
		while true do
			n = n + 1
			t[n], pos = decode_value(text, pos)
			pos = text:find("%S", pos)
			if text:sub(pos, pos) == "]" then
				array_sizes[t] = n
				return t, pos + 1
			end
			pos = pos + 1
		end
	end
	if c == "t" then return true, pos + 4 end
	if c == "f" then return false, pos + 5 end
	if c == "n" then return nil, pos + 4 end
	local stop = text:find("[^%d%.eE%+%-]", pos) or (#text + 1)
	local s = text:sub(pos, stop - 1)
	if mtype and not s:find("[%.eE]") then return math.tointeger(s) or tonumber(s), stop end
	return tonumber(s), stop
end

-- Échanges avec MEX ----------------------------------------------------------------------
local handle -- définie plus bas

local function send(...)
	local out = {}
	encode_list({ ... }, select("#", ...), out)
	out[#out + 1] = "\n"
	io.write(table.concat(out))
	io.flush()
end

-- Demande quelque chose à MEX et attend la réponse. Pendant l'attente, MEX peut lui-même
-- appeler un script (un signal relié, par exemple) : on le sert puis on continue d'attendre.
local function request(...)
	send(...)
	while true do
		local line = io.read("*l")
		if not line then os.exit(0) end
		local msg = decode_value(line, 1)
		local kind = msg[1]
		if kind == "r" then return msg[2] end
		if kind == "e" then error(msg[2], 0) end
		handle(msg)
	end
end

local member_cache = {}
local function members_of(object)
	local key = rawget(object, "__key")
	local members = member_cache[key]
	if not members then
		local reply = request("members", rawget(object, "__id"))
		members = { m = {}, p = {} }
		for _, name in ipairs(reply.m) do members.m[name] = true end
		for _, name in ipairs(reply.p) do members.p[name] = true end
		member_cache[key] = members
	end
	return members
end

local method_closures = {}
local function method_closure(name)
	local closure = method_closures[name]
	if not closure then
		closure = function(self, ...)
			if type(self) ~= "table" or not rawget(self, "__id") then
				error("appelez la méthode avec deux-points : objet:" .. name .. "(...)", 2)
			end
			return request("call", rawget(self, "__id"), name, setmetatable({ n = select("#", ...), ... }, ArgsMT))
		end
		method_closures[name] = closure
	end
	return closure
end

Obj.__index = function(object, key)
	if type(key) ~= "string" then return nil end
	if members_of(object).m[key] then return method_closure(key) end
	return request("get", rawget(object, "__id"), key)
end
Obj.__newindex = function(object, key, value)
	request("set", rawget(object, "__id"), key, value)
end
Obj.__eq = function(a, b) return rawget(a, "__id") == rawget(b, "__id") end
Obj.__tostring = function(object) return "<" .. tostring(rawget(object, "__class")) .. "#" .. tostring(rawget(object, "__id")) .. ">" end

wrap = function(id, class, script)
	local object = instances[id] or proxies[id]
	if not object then
		object = setmetatable({ __id = id, __class = class, __key = (class or "") .. "|" .. (script or "") }, Obj)
		proxies[id] = object
	end
	return object
end

CallableMT.__index = CallableMT
CallableMT.__call = function(self, ...)
	return request("call", self.id, self.method, setmetatable({ n = select("#", ...), ... }, ArgsMT))
end
ClassMT.__index = function(class, key)
	if key == "new" then return function() return request("new", rawget(class, "name")) end end
	return request("constant", rawget(class, "name"), key)
end
ClassMT.__tostring = function(class) return rawget(class, "name") end

-- Ce que les scripts voient ----------------------------------------------------------------
local G = _G
G.Vector2 = setmetatable({ ZERO = vec2(0, 0), ONE = vec2(1, 1), UP = vec2(0, -1), DOWN = vec2(0, 1), LEFT = vec2(-1, 0), RIGHT = vec2(1, 0) },
	{ __call = function(_, x, y) return vec2(x, y) end })
G.Vector3 = setmetatable({ ZERO = vec3(0, 0, 0), ONE = vec3(1, 1, 1), UP = vec3(0, 1, 0) }, { __call = function(_, x, y, z) return vec3(x, y, z) end })
G.Color = setmetatable({ WHITE = color(1, 1, 1, 1), BLACK = color(0, 0, 0, 1), RED = color(1, 0, 0, 1), GREEN = color(0, 1, 0, 1), BLUE = color(0, 0, 1, 1) },
	{ __call = function(_, r, g, b, a) return color(r, g, b, a) end })
G.Rect2 = rect2
G.Callable = function(object, method) return setmetatable({ id = rawget(object, "__id"), method = method }, CallableMT) end
G.mex = {
	load = function(path) return request("load", path) end,
	new = function(class) return request("new", class) end,
	is_valid = function(object) return type(object) == "table" and rawget(object, "__id") ~= nil and request("valid", rawget(object, "__id")) end,
}
G.print = function(...)
	local parts = {}
	for i = 1, select("#", ...) do parts[i] = tostring((select(i, ...))) end
	send("print", table.concat(parts, "\t"))
end

-- Un nom global inconnu est demandé à MEX : Input, Engine... ou une classe (Sprite2D.new()).
local unknown_globals = {}
setmetatable(G, { __index = function(_, key)
	if type(key) ~= "string" or unknown_globals[key] then return nil end
	local value = request("global", key)
	if value == nil then
		unknown_globals[key] = true
	else
		rawset(G, key, value)
	end
	return value
end })

-- Scripts et instances -------------------------------------------------------------------
local scripts = {} -- numéro -> { table du script, métatable des instances }

local function traceback(message)
	return debug.traceback(tostring(message), 2)
end

-- Garde le message et les lignes de la pile qui parlent des scripts du jeu.
local function clean_error(text)
	local lines = {}
	for line in tostring(text):gmatch("[^\n]+") do
		if #lines == 0 or line:find("res://", 1, true) then
			lines[#lines + 1] = (line:gsub("^%s+", "  "))
		end
	end
	return table.concat(lines, "\n")
end

local function copy(value)
	if type(value) ~= "table" or getmetatable(value) == Obj or rawget(value, "__id") then return value end
	local result = setmetatable({}, getmetatable(value))
	for k, v in pairs(value) do result[k] = copy(v) end
	return result
end

local function load_script(sid, path, source, disk_path)
	local chunk, message
	if lua51 then
		chunk, message = loadstring(source, "@" .. path)
	else
		chunk, message = load(source, "@" .. path, "t")
	end
	if not chunk then return send("err", message) end
	local folder = disk_path and disk_path:match("^(.*)[/\\][^/\\]*$")
	if folder and not package.path:find(folder, 1, true) then
		package.path = folder .. "/?.lua;" .. package.path -- require("voisin") cherche à côté du script
	end
	local ok, result = xpcall(chunk, traceback)
	if not ok then return send("err", clean_error(result)) end
	if type(result) ~= "table" then
		return send("err", path .. ":1: le script doit se terminer par « return » suivi de sa table (par exemple : return Joueur)")
	end
	local methods, exports = {}, {}
	for key, value in pairs(result) do
		if type(key) == "string" and type(value) == "function" then methods[#methods + 1] = key end
	end
	table.sort(methods)
	local names = {}
	for key in pairs(type(result.export) == "table" and result.export or {}) do names[#names + 1] = tostring(key) end
	table.sort(names)
	for i, name in ipairs(names) do exports[i] = { name, result.export[name] } end
	local instance_mt = {
		__index = function(object, key)
			local value = result[key]
			if value ~= nil then return value end
			return Obj.__index(object, key)
		end,
		__newindex = function(object, key, value)
			if type(key) == "string" and members_of(object).p[key] then
				request("set", rawget(object, "__id"), key, value)
			else
				rawset(object, key, value)
			end
		end,
		__eq = Obj.__eq,
		__tostring = Obj.__tostring,
	}
	scripts[sid] = { result, instance_mt }
	local description = { extends = result.extends or "Node", methods = methods, exports = exports, signals = result.signals or {}, floats = (mtype == nil) }
	if #methods == 0 then description.methods = setmetatable({ n = 0 }, ArgsMT) end
	if #exports == 0 then description.exports = setmetatable({ n = 0 }, ArgsMT) end
	if #description.signals == 0 then description.signals = setmetatable({ n = 0 }, ArgsMT) end
	send("ok", description)
end

handle = function(msg)
	local kind = msg[1]
	if kind == "call" then
		local instance = instances[msg[2]]
		local method = instance and rawget(instance, "__script")[msg[3]]
		if type(method) ~= "function" then return send("err", "méthode introuvable : " .. tostring(msg[3])) end
		local args = msg[4]
		local n = array_sizes[args] or #args
		local ok, result = xpcall(function() return method(instance, unpack(args, 1, n)) end, traceback)
		if ok then send("ok", result) else send("err", clean_error(result)) end
	elseif kind == "getv" then
		local instance = instances[msg[2]]
		send("ok", instance and rawget(instance, msg[3]))
	elseif kind == "setv" then
		local instance = instances[msg[2]]
		if instance then rawset(instance, msg[3], msg[4]) end
		send("ok", nil)
	elseif kind == "new" then
		local script = scripts[msg[2]]
		if not script then return send("err", "script non chargé") end
		local id, class, path = msg[3], msg[4], msg[5]
		local instance = { __id = id, __class = class, __key = (class or "") .. "|" .. (path or ""), __script = script[1] }
		if type(script[1].export) == "table" then
			for key, value in pairs(script[1].export) do instance[key] = copy(value) end
		end
		setmetatable(instance, script[2])
		instances[id] = instance
		proxies[id] = nil
		send("ok", nil)
	elseif kind == "free" then
		instances[msg[2]] = nil
	elseif kind == "load" then
		load_script(msg[2], msg[3], msg[4], msg[5])
	else
		send("err", "message inconnu : " .. tostring(kind))
	end
end

io.stdout:setvbuf("full")
while true do
	local line = io.read("*l")
	if not line then break end
	local ok, problem = pcall(function() handle((decode_value(line, 1))) end)
	if not ok then send("err", "pont Lua : " .. tostring(problem)) end
end
