# Pont entre MEX et Python : ce fichier est lancé par MEX avec le Python installé sur
# l'ordinateur. Il charge les scripts .py du jeu et échange avec MEX des lignes JSON sur
# l'entrée et la sortie standard. Ne pas modifier : MEX le réécrit.
import sys

if len(sys.argv) > 1 and sys.argv[1] == "--version":
    old = sys.version_info < (3, 6)
    sys.stdout.write("mex-pont python %d.%d.%d%s\n" % (sys.version_info[0], sys.version_info[1], sys.version_info[2], " : trop ancien, il faut Python 3.6 ou plus" if old else ""))
    sys.exit(0)

sys.dont_write_bytecode = True  # pas de dossier __pycache__ dans le projet du jeu

import builtins
import copy as copy_module
import json
import math
import os
import traceback
import types

_out = sys.stdout.buffer
_in = sys.stdin.buffer


# Types de valeurs -------------------------------------------------------------------------
class Vector2(object):
    __slots__ = ("x", "y")

    def __init__(self, x=0.0, y=0.0):
        self.x = x
        self.y = y

    def __add__(self, b): return Vector2(self.x + b.x, self.y + b.y)
    def __sub__(self, b): return Vector2(self.x - b.x, self.y - b.y)
    def __mul__(self, b): return Vector2(self.x * b.x, self.y * b.y) if isinstance(b, Vector2) else Vector2(self.x * b, self.y * b)
    def __rmul__(self, b): return Vector2(self.x * b, self.y * b)
    def __truediv__(self, b): return Vector2(self.x / b.x, self.y / b.y) if isinstance(b, Vector2) else Vector2(self.x / b, self.y / b)
    def __neg__(self): return Vector2(-self.x, -self.y)
    def __eq__(self, b): return isinstance(b, Vector2) and self.x == b.x and self.y == b.y
    def __ne__(self, b): return not self.__eq__(b)
    def __hash__(self): return hash((self.x, self.y))
    def __repr__(self): return "(%s, %s)" % (self.x, self.y)
    def __iter__(self): return iter((self.x, self.y))
    def length(self): return math.hypot(self.x, self.y)
    def length_squared(self): return self.x * self.x + self.y * self.y

    def normalized(self):
        l = self.length()
        return Vector2() if l == 0 else Vector2(self.x / l, self.y / l)

    def dot(self, b): return self.x * b.x + self.y * b.y
    def distance_to(self, b): return (b - self).length()
    def direction_to(self, b): return (b - self).normalized()
    def lerp(self, b, t): return Vector2(self.x + (b.x - self.x) * t, self.y + (b.y - self.y) * t)
    def angle(self): return math.atan2(self.y, self.x)

    def rotated(self, a):
        c, s = math.cos(a), math.sin(a)
        return Vector2(self.x * c - self.y * s, self.x * s + self.y * c)


Vector2.ZERO, Vector2.ONE = Vector2(0, 0), Vector2(1, 1)
Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT = Vector2(0, -1), Vector2(0, 1), Vector2(-1, 0), Vector2(1, 0)


class Vector3(object):
    __slots__ = ("x", "y", "z")

    def __init__(self, x=0.0, y=0.0, z=0.0):
        self.x = x
        self.y = y
        self.z = z

    def __add__(self, b): return Vector3(self.x + b.x, self.y + b.y, self.z + b.z)
    def __sub__(self, b): return Vector3(self.x - b.x, self.y - b.y, self.z - b.z)
    def __mul__(self, b): return Vector3(self.x * b.x, self.y * b.y, self.z * b.z) if isinstance(b, Vector3) else Vector3(self.x * b, self.y * b, self.z * b)
    def __rmul__(self, b): return Vector3(self.x * b, self.y * b, self.z * b)
    def __truediv__(self, b): return Vector3(self.x / b.x, self.y / b.y, self.z / b.z) if isinstance(b, Vector3) else Vector3(self.x / b, self.y / b, self.z / b)
    def __neg__(self): return Vector3(-self.x, -self.y, -self.z)
    def __eq__(self, b): return isinstance(b, Vector3) and self.x == b.x and self.y == b.y and self.z == b.z
    def __ne__(self, b): return not self.__eq__(b)
    def __hash__(self): return hash((self.x, self.y, self.z))
    def __repr__(self): return "(%s, %s, %s)" % (self.x, self.y, self.z)
    def __iter__(self): return iter((self.x, self.y, self.z))
    def length(self): return math.sqrt(self.x * self.x + self.y * self.y + self.z * self.z)
    def length_squared(self): return self.x * self.x + self.y * self.y + self.z * self.z

    def normalized(self):
        l = self.length()
        return Vector3() if l == 0 else Vector3(self.x / l, self.y / l, self.z / l)

    def dot(self, b): return self.x * b.x + self.y * b.y + self.z * b.z
    def cross(self, b): return Vector3(self.y * b.z - self.z * b.y, self.z * b.x - self.x * b.z, self.x * b.y - self.y * b.x)
    def distance_to(self, b): return (b - self).length()
    def lerp(self, b, t): return Vector3(self.x + (b.x - self.x) * t, self.y + (b.y - self.y) * t, self.z + (b.z - self.z) * t)


Vector3.ZERO, Vector3.ONE, Vector3.UP = Vector3(0, 0, 0), Vector3(1, 1, 1), Vector3(0, 1, 0)


class Color(object):
    __slots__ = ("r", "g", "b", "a")

    def __init__(self, r=0.0, g=0.0, b=0.0, a=1.0):
        self.r = r
        self.g = g
        self.b = b
        self.a = a

    def __eq__(self, o): return isinstance(o, Color) and (self.r, self.g, self.b, self.a) == (o.r, o.g, o.b, o.a)
    def __ne__(self, o): return not self.__eq__(o)
    def __hash__(self): return hash((self.r, self.g, self.b, self.a))
    def __repr__(self): return "(%s, %s, %s, %s)" % (self.r, self.g, self.b, self.a)
    def lerp(self, o, t): return Color(self.r + (o.r - self.r) * t, self.g + (o.g - self.g) * t, self.b + (o.b - self.b) * t, self.a + (o.a - self.a) * t)


Color.WHITE, Color.BLACK = Color(1, 1, 1, 1), Color(0, 0, 0, 1)
Color.RED, Color.GREEN, Color.BLUE = Color(1, 0, 0, 1), Color(0, 1, 0, 1), Color(0, 0, 1, 1)


class Rect2(object):
    __slots__ = ("position", "size")

    def __init__(self, x=0.0, y=0.0, w=0.0, h=0.0):
        if isinstance(x, Vector2):
            self.position, self.size = Vector2(x.x, x.y), Vector2(y.x, y.y)
        else:
            self.position, self.size = Vector2(x, y), Vector2(w, h)

    def __eq__(self, o): return isinstance(o, Rect2) and self.position == o.position and self.size == o.size
    def __repr__(self): return "[%r, %r]" % (self.position, self.size)

    def has_point(self, p):
        return p.x >= self.position.x and p.y >= self.position.y and p.x < self.position.x + self.size.x and p.y < self.position.y + self.size.y


class Callable(object):
    __slots__ = ("id", "method")

    def __init__(self, target, method):
        self.id = target if isinstance(target, int) else target._id
        self.method = method

    def __call__(self, *args): return request("call", self.id, self.method, list(args))
    def call(self, *args): return request("call", self.id, self.method, list(args))


class Signal(object):
    __slots__ = ("id", "name")

    def __init__(self, target, name):
        self.id = target if isinstance(target, int) else target._id
        self.name = name

    def connect(self, callable_): return request("call", self.id, "connect", [self.name, callable_])
    def emit(self, *args): return request("call", self.id, "emit_signal", [self.name] + list(args))


# Objets de MEX vus depuis Python ------------------------------------------------------------
_member_cache = {}


def _members_of(target):
    members = _member_cache.get(target._key)
    if members is None:
        reply = request("members", target._id)
        members = (frozenset(reply["m"]), frozenset(reply["p"]))
        _member_cache[target._key] = members
    return members


class _Method(object):
    __slots__ = ("id", "name")

    def __init__(self, id_, name):
        self.id = id_
        self.name = name

    def __call__(self, *args): return request("call", self.id, self.name, list(args))


class Obj(object):
    """Un objet de MEX : objet.propriete se lit et s'écrit, objet.methode(...) s'appelle."""
    __slots__ = ("_id", "_cls", "_key")

    def __getattr__(self, name):  # seulement quand Python ne trouve pas le nom lui-même
        if name[:1] == "_":
            raise AttributeError(name)
        if name in _members_of(self)[0]:
            return _Method(self._id, name)
        return request("get", self._id, name)

    def __setattr__(self, name, value):
        if name[:1] == "_":
            object.__setattr__(self, name, value)
        else:
            request("set", self._id, name, value)

    def __eq__(self, other): return isinstance(other, Obj) and other._id == self._id
    def __ne__(self, other): return not self.__eq__(other)
    def __hash__(self): return hash(self._id)
    def __repr__(self): return "<%s#%d>" % (self._cls, self._id)


class Script(Obj):
    """Classe de base des scripts : class Joueur(Script)."""
    extends = "Node"
    exports = {}
    signals = []

    def __setattr__(self, name, value):
        if name[:1] != "_" and name not in self.__dict__ and name in _members_of(self)[1]:
            request("set", self._id, name, value)
        else:
            object.__setattr__(self, name, value)


class _ClassRef(object):
    __slots__ = ("_name",)

    def __init__(self, name): object.__setattr__(self, "_name", name)
    def new(self): return request("new", self._name)
    def __call__(self): return request("new", self._name)
    def __repr__(self): return self._name

    def __getattr__(self, name):
        if name[:1] == "_":
            raise AttributeError(name)
        return request("constant", self._name, name)


class _Global(object):
    """Input, Engine... : l'objet de MEX n'est demandé qu'au moment de s'en servir."""
    __slots__ = ("_name",)

    def __init__(self, name): object.__setattr__(self, "_name", name)

    def __getattr__(self, name):
        if name[:1] == "_":
            raise AttributeError(name)
        return getattr(request("global", self._name), name)

    def __setattr__(self, name, value): setattr(request("global", self._name), name, value)
    def __repr__(self): return self._name


_instances = {}


def _wrap(id_, cls, script):
    instance = _instances.get(id_)
    if instance is not None:
        return instance
    target = Obj()
    object.__setattr__(target, "_id", id_)
    object.__setattr__(target, "_cls", cls)
    object.__setattr__(target, "_key", "%s|%s" % (cls or "", script or ""))
    return target


# JSON -------------------------------------------------------------------------------------
def _hook(d):
    if len(d) == 1:
        if "_v2" in d:
            return Vector2(*d["_v2"])
        if "_o" in d:
            return _wrap(*d["_o"])
        if "_v3" in d:
            return Vector3(*d["_v3"])
        if "_c" in d:
            return Color(*d["_c"])
        if "_r2" in d:
            return Rect2(*d["_r2"])
        if "_f" in d:
            return Callable(*d["_f"])
        if "_s" in d:
            return Signal(*d["_s"])
        if "_k" in d:
            return _ClassRef(d["_k"])
    return d


def _default(value):
    if isinstance(value, Obj):
        return {"_o": [value._id]}
    if isinstance(value, Vector2):
        return {"_v2": [value.x, value.y]}
    if isinstance(value, Vector3):
        return {"_v3": [value.x, value.y, value.z]}
    if isinstance(value, Color):
        return {"_c": [value.r, value.g, value.b, value.a]}
    if isinstance(value, Rect2):
        return {"_r2": [value.position.x, value.position.y, value.size.x, value.size.y]}
    if isinstance(value, Callable):
        return {"_f": [value.id, value.method]}
    if isinstance(value, Signal):
        return {"_s": [value.id, value.name]}
    if isinstance(value, _ClassRef):
        return value._name
    if isinstance(value, _Global):
        return {"_o": [request("global", value._name)._id]}
    if isinstance(value, (set, frozenset, tuple)):
        return list(value)
    return "<%s>" % type(value).__name__


_decoder = json.JSONDecoder(object_hook=_hook)
_encoder = json.JSONEncoder(default=_default, ensure_ascii=False, separators=(",", ":"), allow_nan=False)


def _send(*message):
    try:
        text = _encoder.encode(message)
    except ValueError:  # NaN ou infini
        text = json.dumps(["err", "valeur non transmissible (nombre infini ou indéfini)"]) if message[0] == "ok" else _encoder.encode([message[0]])
    _out.write(text.encode("utf-8") + b"\n")
    _out.flush()


def request(*message):
    """Demande quelque chose à MEX et attend la réponse. Pendant l'attente, MEX peut lui-même
    appeler un script (un signal relié, par exemple) : on le sert puis on continue d'attendre."""
    _send(*message)
    while True:
        line = _in.readline()
        if not line:
            os._exit(0)
        reply = _decoder.decode(line.decode("utf-8"))
        kind = reply[0]
        if kind == "r":
            return reply[1]
        if kind == "e":
            raise RuntimeError(reply[1])
        _handle(reply)


# Ce que les scripts voient ------------------------------------------------------------------
class _Mex(object):
    @staticmethod
    def load(path): return request("load", path)

    @staticmethod
    def new(cls): return request("new", cls)

    @staticmethod
    def is_valid(target): return isinstance(target, Obj) and request("valid", target._id) is True

    @staticmethod
    def get_global(name): return request("global", name)


class _PrintStream(object):
    """print() et sys.stdout vont dans la sortie de MEX, ligne par ligne."""
    encoding = "utf-8"

    def __init__(self, kind):
        self.kind = kind
        self.pending = ""

    def write(self, text):
        self.pending += str(text)
        while "\n" in self.pending:
            line, self.pending = self.pending.split("\n", 1)
            _send(self.kind, line)
        return len(text)

    def flush(self):
        if self.pending:
            _send(self.kind, self.pending)
            self.pending = ""

    def isatty(self): return False


sys.stdout = _PrintStream("print")
for _name, _value in (("Vector2", Vector2), ("Vector3", Vector3), ("Color", Color), ("Rect2", Rect2), ("Callable", Callable), ("Script", Script), ("mex", _Mex), ("load", _Mex.load)):
    setattr(builtins, _name, _value)

_defined = set()


def _define_globals():
    names = request("globals")
    for name in names["s"]:
        if name not in _defined and not hasattr(builtins, name):
            _defined.add(name)
            setattr(builtins, name, _Global(name))
    for name in names["k"]:
        if name not in _defined and not hasattr(builtins, name):
            _defined.add(name)
            setattr(builtins, name, _ClassRef(name))


# Scripts et instances -----------------------------------------------------------------------
_scripts = {}


def _describe_error(error):
    """« res://joueur.py:12: NameError: ... » suivi des lignes de la pile qui citent le jeu."""
    head = "%s: %s" % (type(error).__name__, error)
    if isinstance(error, SyntaxError) and error.filename:
        return "%s:%s: SyntaxError: %s" % (error.filename, error.lineno or 1, error.msg)
    frames = [frame for frame in traceback.extract_tb(error.__traceback__) if str(frame.filename).startswith("res://")]
    lines = []
    if frames:
        head = "%s:%d: %s" % (frames[-1].filename, frames[-1].lineno, head)
        for frame in frames[-6:]:
            lines.append('  File "%s", line %d, in %s' % (frame.filename, frame.lineno, frame.name))
    return "\n".join([head] + lines)


def _load_script(sid, path, source, disk_path):
    _define_globals()
    if disk_path:
        folder = os.path.dirname(disk_path)
        if folder not in sys.path:
            sys.path.insert(0, folder)  # « import voisin » cherche à côté du script
    module = types.ModuleType("mex_script_%d" % sid)
    module.__file__ = disk_path or path
    code = compile(source, path, "exec")
    exec(code, module.__dict__)
    found = None
    for value in module.__dict__.values():
        if isinstance(value, type) and issubclass(value, Script) and value is not Script and value.__module__ == module.__name__:
            found = value
    if found is None:
        raise RuntimeError("%s:1: le script doit définir une classe qui hérite de Script : class Joueur(Script):" % path)
    methods = set()
    for cls in found.__mro__:
        if cls in (Script, Obj, object):
            continue
        for name, value in cls.__dict__.items():
            if callable(value) and not (name.startswith("__") and name.endswith("__")):
                methods.add(name)
    _scripts[sid] = found
    exports = found.exports if isinstance(found.exports, dict) else {}
    return {"extends": found.extends, "methods": sorted(methods), "exports": [[name, value] for name, value in exports.items()], "signals": list(found.signals), "floats": False}


def _handle(message):
    kind = message[0]
    try:
        if kind == "call":
            instance = _instances.get(message[1])
            method = getattr(type(instance), message[2], None) if instance is not None else None
            if method is None:
                _send("err", "méthode introuvable : %s" % message[2])
                return
            _send("ok", method(instance, *message[3]))
        elif kind == "getv":
            instance = _instances.get(message[1])
            _send("ok", instance.__dict__.get(message[2]) if instance is not None else None)
        elif kind == "setv":
            instance = _instances.get(message[1])
            if instance is not None:
                instance.__dict__[message[2]] = message[3]
            _send("ok", None)
        elif kind == "new":
            cls = _scripts.get(message[1])
            if cls is None:
                _send("err", "script non chargé")
                return
            _define_globals()
            instance = cls.__new__(cls)
            object.__setattr__(instance, "_id", message[2])
            object.__setattr__(instance, "_cls", message[3])
            object.__setattr__(instance, "_key", "%s|%s" % (message[3] or "", message[4] or ""))
            if isinstance(cls.exports, dict):
                for name, value in cls.exports.items():
                    instance.__dict__[name] = copy_module.deepcopy(value)
            _instances[message[2]] = instance
            if "__init__" in cls.__dict__:
                instance.__init__()
            _send("ok", None)
        elif kind == "free":
            _instances.pop(message[1], None)
        elif kind == "load":
            _send("ok", _load_script(message[1], message[2], message[3], message[4]))
        else:
            _send("err", "message inconnu : %s" % kind)
    except BaseException as error:  # y compris SystemExit : le jeu continue
        _send("err", _describe_error(error))


while True:
    _line = _in.readline()
    if not _line:
        break
    try:
        _message = _decoder.decode(_line.decode("utf-8"))
    except ValueError as _error:
        _send("err", "pont Python : %s" % _error)
        continue
    _handle(_message)
