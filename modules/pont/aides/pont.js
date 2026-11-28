// Pont entre MEX et JavaScript : ce fichier est lancé par MEX avec Node.js installé sur
// l'ordinateur. Il charge les scripts .js du jeu et échange avec MEX des lignes JSON sur
// l'entrée et la sortie standard. Ne pas modifier : MEX le réécrit.
'use strict';
const fs = require('fs');
const vm = require('vm');
const path = require('path');
const Module = require('module');

if (process.argv[2] === '--version') {
	const major = parseInt(process.versions.node, 10);
	fs.writeSync(1, 'mex-pont node ' + process.versions.node + (major < 12 ? ' : trop ancien, il faut Node.js 12 ou plus' : '') + '\n');
	process.exit(0);
}

// Types de valeurs -----------------------------------------------------------------------
class Vector2 {
	constructor(x = 0, y = 0) { this.x = x; this.y = y; }
	add(b) { return new Vector2(this.x + b.x, this.y + b.y); }
	sub(b) { return new Vector2(this.x - b.x, this.y - b.y); }
	mul(b) { return typeof b === 'number' ? new Vector2(this.x * b, this.y * b) : new Vector2(this.x * b.x, this.y * b.y); }
	div(b) { return typeof b === 'number' ? new Vector2(this.x / b, this.y / b) : new Vector2(this.x / b.x, this.y / b.y); }
	neg() { return new Vector2(-this.x, -this.y); }
	equals(b) { return b instanceof Vector2 && this.x === b.x && this.y === b.y; }
	length() { return Math.hypot(this.x, this.y); }
	length_squared() { return this.x * this.x + this.y * this.y; }
	normalized() { const l = this.length(); return l === 0 ? new Vector2() : new Vector2(this.x / l, this.y / l); }
	dot(b) { return this.x * b.x + this.y * b.y; }
	distance_to(b) { return b.sub(this).length(); }
	direction_to(b) { return b.sub(this).normalized(); }
	lerp(b, t) { return new Vector2(this.x + (b.x - this.x) * t, this.y + (b.y - this.y) * t); }
	angle() { return Math.atan2(this.y, this.x); }
	rotated(a) { const c = Math.cos(a), s = Math.sin(a); return new Vector2(this.x * c - this.y * s, this.x * s + this.y * c); }
	toString() { return '(' + this.x + ', ' + this.y + ')'; }
	toJSON() { return { _v2: [this.x, this.y] }; }
	static get ZERO() { return new Vector2(0, 0); }
	static get ONE() { return new Vector2(1, 1); }
	static get UP() { return new Vector2(0, -1); }
	static get DOWN() { return new Vector2(0, 1); }
	static get LEFT() { return new Vector2(-1, 0); }
	static get RIGHT() { return new Vector2(1, 0); }
}
class Vector3 {
	constructor(x = 0, y = 0, z = 0) { this.x = x; this.y = y; this.z = z; }
	add(b) { return new Vector3(this.x + b.x, this.y + b.y, this.z + b.z); }
	sub(b) { return new Vector3(this.x - b.x, this.y - b.y, this.z - b.z); }
	mul(b) { return typeof b === 'number' ? new Vector3(this.x * b, this.y * b, this.z * b) : new Vector3(this.x * b.x, this.y * b.y, this.z * b.z); }
	div(b) { return typeof b === 'number' ? new Vector3(this.x / b, this.y / b, this.z / b) : new Vector3(this.x / b.x, this.y / b.y, this.z / b.z); }
	neg() { return new Vector3(-this.x, -this.y, -this.z); }
	equals(b) { return b instanceof Vector3 && this.x === b.x && this.y === b.y && this.z === b.z; }
	length() { return Math.hypot(this.x, this.y, this.z); }
	length_squared() { return this.x * this.x + this.y * this.y + this.z * this.z; }
	normalized() { const l = this.length(); return l === 0 ? new Vector3() : new Vector3(this.x / l, this.y / l, this.z / l); }
	dot(b) { return this.x * b.x + this.y * b.y + this.z * b.z; }
	cross(b) { return new Vector3(this.y * b.z - this.z * b.y, this.z * b.x - this.x * b.z, this.x * b.y - this.y * b.x); }
	distance_to(b) { return b.sub(this).length(); }
	lerp(b, t) { return new Vector3(this.x + (b.x - this.x) * t, this.y + (b.y - this.y) * t, this.z + (b.z - this.z) * t); }
	toString() { return '(' + this.x + ', ' + this.y + ', ' + this.z + ')'; }
	toJSON() { return { _v3: [this.x, this.y, this.z] }; }
	static get ZERO() { return new Vector3(0, 0, 0); }
	static get ONE() { return new Vector3(1, 1, 1); }
	static get UP() { return new Vector3(0, 1, 0); }
}
class Color {
	constructor(r = 0, g = 0, b = 0, a = 1) { this.r = r; this.g = g; this.b = b; this.a = a; }
	equals(o) { return o instanceof Color && this.r === o.r && this.g === o.g && this.b === o.b && this.a === o.a; }
	lerp(o, t) { return new Color(this.r + (o.r - this.r) * t, this.g + (o.g - this.g) * t, this.b + (o.b - this.b) * t, this.a + (o.a - this.a) * t); }
	toString() { return '(' + this.r + ', ' + this.g + ', ' + this.b + ', ' + this.a + ')'; }
	toJSON() { return { _c: [this.r, this.g, this.b, this.a] }; }
	static get WHITE() { return new Color(1, 1, 1, 1); }
	static get BLACK() { return new Color(0, 0, 0, 1); }
	static get RED() { return new Color(1, 0, 0, 1); }
	static get GREEN() { return new Color(0, 1, 0, 1); }
	static get BLUE() { return new Color(0, 0, 1, 1); }
}
class Rect2 {
	constructor(x = 0, y = 0, w = 0, h = 0) {
		if (x instanceof Vector2) { this.position = new Vector2(x.x, x.y); this.size = new Vector2(y.x, y.y); } else { this.position = new Vector2(x, y); this.size = new Vector2(w, h); }
	}
	has_point(p) { return p.x >= this.position.x && p.y >= this.position.y && p.x < this.position.x + this.size.x && p.y < this.position.y + this.size.y; }
	toString() { return '[' + this.position + ', ' + this.size + ']'; }
	toJSON() { return { _r2: [this.position.x, this.position.y, this.size.x, this.size.y] }; }
}
class Callable {
	constructor(object, method) { this.id = typeof object === 'number' ? object : object.__id; this.method = method; }
	call(...args) { return request(['call', this.id, this.method, args]); }
	toJSON() { return { _f: [this.id, this.method] }; }
}
class Signal {
	constructor(id, name) { this.id = id; this.name = name; }
	connect(callable) { return request(['call', this.id, 'connect', [this.name, callable]]); }
	emit(...args) { return request(['call', this.id, 'emit_signal', [this.name, ...args]]); }
	toJSON() { return { _s: [this.id, this.name] }; }
}

// Échanges avec MEX ----------------------------------------------------------------------
const input = Buffer.alloc(65536);
let parts = [];
let rest = null;
function readLine() {
	for (;;) {
		if (rest) {
			const end = rest.indexOf(10);
			if (end >= 0) {
				parts.push(rest.subarray(0, end));
				const line = Buffer.concat(parts).toString('utf8');
				parts = [];
				rest = end + 1 < rest.length ? rest.subarray(end + 1) : null;
				return line;
			}
			parts.push(rest);
			rest = null;
		}
		let count;
		try {
			count = fs.readSync(0, input, 0, input.length, null);
		} catch (error) {
			if (error.code === 'EAGAIN') { continue; }
			if (error.code === 'EOF') { return null; }
			throw error;
		}
		if (count === 0) { return null; }
		rest = Buffer.from(input.subarray(0, count));
	}
}

function send(message) {
	const text = JSON.stringify(message, (key, value) => (typeof value === 'number' && !isFinite(value) ? 0 : value)) + '\n';
	const data = Buffer.from(text, 'utf8');
	let done = 0;
	while (done < data.length) {
		try {
			done += fs.writeSync(1, data, done, data.length - done);
		} catch (error) {
			if (error.code !== 'EAGAIN') { process.exit(0); }
		}
	}
}

const instances = new Map(); // identifiant -> instance de script (son Proxy)
const seen = new Map(); // identifiant -> WeakRef d'un objet déjà vu
function wrap(id, cls, script) {
	const instance = instances.get(id);
	if (instance) { return instance; }
	if (typeof WeakRef === 'function') {
		const known = seen.get(id);
		const object = known && known.deref();
		if (object) { return object; }
	}
	const object = new Proxy({ id, cls, key: (cls || '') + '|' + (script || '') }, objectHandler);
	if (typeof WeakRef === 'function') {
		if (seen.size > 20000) { for (const [key, ref] of seen) { if (!ref.deref()) { seen.delete(key); } } }
		seen.set(id, new WeakRef(object));
	}
	return object;
}

function revive(key, value) {
	if (value === null || typeof value !== 'object' || Array.isArray(value)) { return value; }
	let v;
	if ((v = value._v2)) { return new Vector2(v[0], v[1]); }
	if ((v = value._o)) { return wrap(v[0], v[1], v[2]); }
	if ((v = value._v3)) { return new Vector3(v[0], v[1], v[2]); }
	if ((v = value._c)) { return new Color(v[0], v[1], v[2], v[3]); }
	if ((v = value._r2)) { return new Rect2(v[0], v[1], v[2], v[3]); }
	if ((v = value._f)) { return new Callable(v[0], v[1]); }
	if ((v = value._s)) { return new Signal(v[0], v[1]); }
	if ((v = value._k)) { return classRef(v); }
	return value;
}

// Demande quelque chose à MEX et attend la réponse. Pendant l'attente, MEX peut lui-même
// appeler un script (un signal relié, par exemple) : on le sert puis on continue d'attendre.
function request(message) {
	send(message);
	for (;;) {
		const line = readLine();
		if (line === null) { process.exit(0); }
		const reply = JSON.parse(line, revive);
		if (reply[0] === 'r') { return reply[1] === null ? undefined : reply[1]; }
		if (reply[0] === 'e') { throw new Error(reply[1]); }
		handle(reply);
	}
}

const memberCache = new Map();
function membersOf(target) {
	let members = memberCache.get(target.key);
	if (!members) {
		const reply = request(['members', target.id]);
		members = { m: new Set(reply.m), p: new Set(reply.p) };
		memberCache.set(target.key, members);
	}
	return members;
}

const objectHandler = {
	get(target, name) {
		if (typeof name === 'symbol') { return name === Symbol.toPrimitive ? () => '<' + target.cls + '#' + target.id + '>' : undefined; }
		if (name === '__id') { return target.id; }
		if (name === 'toJSON') { return () => ({ _o: [target.id] }); }
		if (name === 'toString') { return () => '<' + target.cls + '#' + target.id + '>'; }
		if (name === 'equals') { return (other) => other != null && other.__id === target.id; }
		if (name === 'then' || name === 'constructor' || name === 'inspect') { return undefined; }
		if (membersOf(target).m.has(name)) { return (...args) => request(['call', target.id, name, args]); }
		return request(['get', target.id, name]);
	},
	set(target, name, value) {
		request(['set', target.id, name, value]);
		return true;
	},
	has(target, name) {
		const members = membersOf(target);
		return members.m.has(name) || members.p.has(name);
	},
};

// Instance de script : ses propres champs et méthodes d'abord, puis ceux du nœud.
const instanceHandler = {
	get(target, name, receiver) {
		if (typeof name === 'symbol') { return name in target.self ? Reflect.get(target.self, name, receiver) : objectHandler.get(target, name); }
		if (name === '__id') { return target.id; }
		if (name === 'toJSON') { return () => ({ _o: [target.id] }); }
		if (name === 'equals') { return (other) => other != null && other.__id === target.id; }
		if (name in target.self && name !== 'toString' && name !== 'constructor') { return Reflect.get(target.self, name, receiver); }
		return objectHandler.get(target, name);
	},
	set(target, name, value) {
		if (typeof name === 'string' && !Object.prototype.hasOwnProperty.call(target.self, name) && membersOf(target).p.has(name)) {
			request(['set', target.id, name, value]);
		} else {
			target.self[name] = value;
		}
		return true;
	},
	has(target, name) { return name in target.self || objectHandler.has(target, name); },
};

const classRefs = new Map();
function classRef(name) {
	let ref = classRefs.get(name);
	if (!ref) {
		ref = new Proxy({ name }, {
			get(target, key) {
				if (key === 'new') { return () => request(['new', name]); }
				if (key === 'toJSON') { return () => name; }
				if (typeof key === 'symbol' || key === 'toString') { return () => name; }
				return request(['constant', name, key]);
			},
		});
		classRefs.set(name, ref);
	}
	return ref;
}

// Ce que les scripts voient ----------------------------------------------------------------
const mex = {
	load: (resource) => request(['load', resource]),
	new: (cls) => request(['new', cls]),
	global: (name) => request(['global', name]),
	is_valid: (object) => object != null && typeof object.__id === 'number' && request(['valid', object.__id]) === true,
};
function print(...values) {
	send(['print', values.map((value) => (typeof value === 'string' ? value : String(value))).join(' ')]);
}
Object.assign(globalThis, { Vector2, Vector3, Color, Rect2, Callable, mex, print, load: mex.load });
console.log = print;
console.info = print;
console.warn = (...values) => send(['error', values.map(String).join(' ')]);
console.error = console.warn;

// Input, Engine... et les classes de MEX (Sprite2D.new()) deviennent des noms globaux, sauf
// ceux que JavaScript emploie déjà : mex.global("Nom") les donne toujours.
const definedGlobals = new Set();
function defineGlobals() {
	const names = request(['globals']);
	for (const name of names.s) {
		if (definedGlobals.has(name) || name in globalThis) { continue; }
		definedGlobals.add(name);
		Object.defineProperty(globalThis, name, { configurable: true, get: () => request(['global', name]) });
	}
	for (const name of names.k) {
		if (definedGlobals.has(name) || name in globalThis) { continue; }
		definedGlobals.add(name);
		Object.defineProperty(globalThis, name, { configurable: true, value: classRef(name) });
	}
}

// Scripts et instances -------------------------------------------------------------------
const scripts = new Map();

// « res://joueur.js:12: TypeError: ... » suivi des lignes de la pile qui citent le jeu.
function describeError(error) {
	if (!(error instanceof Error)) { return String(error); }
	const stack = String(error.stack || '').split('\n');
	if (error instanceof SyntaxError && /^res:\/\/.*:\d+$/.test(stack[0])) {
		return stack[0] + ': ' + error.name + ': ' + error.message;
	}
	const frames = stack.filter((line) => line.includes('res://') && /^\s+at /.test(line));
	let head = error.name + ': ' + error.message;
	if (frames.length) {
		const where = /(res:\/\/[^)]*?):(\d+):\d+\)?$/.exec(frames[0]);
		if (where) { head = where[1] + ':' + where[2] + ': ' + head; }
	}
	return [head].concat(frames.slice(0, 6).map((line) => '  ' + line.trim())).join('\n');
}

function copy(value) {
	if (Array.isArray(value)) { return value.map(copy); }
	if (value instanceof Vector2 || value instanceof Vector3 || value instanceof Color || value instanceof Rect2) { return revive('', value.toJSON()); }
	if (value !== null && typeof value === 'object' && Object.getPrototypeOf(value) === Object.prototype) {
		const result = {};
		for (const key of Object.keys(value)) { result[key] = copy(value[key]); }
		return result;
	}
	return value;
}

function loadScript(sid, resource, source, diskPath) {
	defineGlobals();
	const holder = { exports: {} };
	const compiled = new vm.Script('(function (module, exports, require, __filename, __dirname) {' + source + '\n})', { filename: resource });
	const localRequire = diskPath && Module.createRequire ? Module.createRequire(diskPath) : require;
	compiled.runInThisContext().call(holder.exports, holder, holder.exports, localRequire, diskPath || resource, diskPath ? path.dirname(diskPath) : '');
	const cls = holder.exports;
	if (typeof cls !== 'function') {
		throw new Error(resource + ':1: le script doit se terminer par « module.exports = SaClasse; »');
	}
	const methods = new Set();
	for (let proto = cls.prototype; proto && proto !== Object.prototype; proto = Object.getPrototypeOf(proto)) {
		for (const name of Object.getOwnPropertyNames(proto)) {
			const descriptor = Object.getOwnPropertyDescriptor(proto, name);
			if (name !== 'constructor' && descriptor && typeof descriptor.value === 'function') { methods.add(name); }
		}
	}
	scripts.set(sid, cls);
	return {
		extends: cls.extends || 'Node',
		methods: Array.from(methods).sort(),
		exports: Object.keys(cls.exports || {}).map((name) => [name, cls.exports[name]]),
		signals: cls.signals || [],
		floats: true,
	};
}

function handle(message) {
	const kind = message[0];
	try {
		if (kind === 'call') {
			const instance = instances.get(message[1]);
			const target = instance && instance.__self;
			if (!target || typeof target[message[2]] !== 'function') { return send(['err', 'méthode introuvable : ' + message[2]]); }
			const result = target[message[2]].apply(instance, message[3]);
			send(['ok', result === undefined ? null : result]);
		} else if (kind === 'getv') {
			const instance = instances.get(message[1]);
			const value = instance ? instance.__self[message[2]] : null;
			send(['ok', value === undefined ? null : value]);
		} else if (kind === 'setv') {
			const instance = instances.get(message[1]);
			if (instance) { instance.__self[message[2]] = message[3]; }
			send(['ok', null]);
		} else if (kind === 'new') {
			const cls = scripts.get(message[1]);
			if (!cls) { return send(['err', 'script non chargé']); }
			defineGlobals();
			const self = new cls();
			for (const name of Object.keys(cls.exports || {})) { self[name] = copy(cls.exports[name]); }
			const target = { id: message[2], cls: message[3], key: (message[3] || '') + '|' + (message[4] || ''), self };
			const handler = Object.assign({}, instanceHandler);
			const baseGet = instanceHandler.get;
			handler.get = (t, name, receiver) => (name === '__self' ? self : baseGet(t, name, receiver));
			instances.set(message[2], new Proxy(target, handler));
			seen.delete(message[2]);
			send(['ok', null]);
		} else if (kind === 'free') {
			instances.delete(message[1]);
		} else if (kind === 'load') {
			send(['ok', loadScript(message[1], message[2], message[3], message[4])]);
		} else {
			send(['err', 'message inconnu : ' + kind]);
		}
	} catch (error) {
		send(['err', describeError(error)]);
	}
}

for (;;) {
	const line = readLine();
	if (line === null) { break; }
	let message;
	try {
		message = JSON.parse(line, revive);
	} catch (error) {
		send(['err', 'pont JavaScript : ' + error.message]);
		continue;
	}
	handle(message);
}
