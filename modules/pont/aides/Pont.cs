// Pont entre MEX et C# : ce fichier est compilé par MEX avec les scripts .cs du jeu, par le
// compilateur C# installé sur l'ordinateur (csc du .NET Framework sous Windows, mcs de Mono
// ailleurs). Le programme obtenu échange avec MEX des lignes JSON sur l'entrée et la sortie
// standard. Écrit en C# 5 pour le compilateur fourni avec Windows. Ne pas modifier : MEX le
// réécrit.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Dynamic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;

namespace Mex
{
	/// <summary>Classe de MEX que le script étend : [Extends("Node2D")].</summary>
	[AttributeUsage(AttributeTargets.Class)]
	public sealed class ExtendsAttribute : Attribute
	{
		public readonly string Name;
		public ExtendsAttribute(string name) { Name = name; }
	}

	/// <summary>Champ public réglable dans l'inspecteur : [Export] public double vitesse = 200;</summary>
	[AttributeUsage(AttributeTargets.Field)]
	public sealed class ExportAttribute : Attribute { }

	/// <summary>Signal déclaré par le script : [Signal("touche")] sur la classe.</summary>
	[AttributeUsage(AttributeTargets.Class, AllowMultiple = true)]
	public sealed class SignalAttribute : Attribute
	{
		public readonly string Name;
		public SignalAttribute(string name) { Name = name; }
	}

	public struct Vector2
	{
		public double x, y;
		public Vector2(double x, double y) { this.x = x; this.y = y; }
		public static Vector2 operator +(Vector2 a, Vector2 b) { return new Vector2(a.x + b.x, a.y + b.y); }
		public static Vector2 operator -(Vector2 a, Vector2 b) { return new Vector2(a.x - b.x, a.y - b.y); }
		public static Vector2 operator -(Vector2 a) { return new Vector2(-a.x, -a.y); }
		public static Vector2 operator *(Vector2 a, double b) { return new Vector2(a.x * b, a.y * b); }
		public static Vector2 operator *(double a, Vector2 b) { return new Vector2(a * b.x, a * b.y); }
		public static Vector2 operator *(Vector2 a, Vector2 b) { return new Vector2(a.x * b.x, a.y * b.y); }
		public static Vector2 operator /(Vector2 a, double b) { return new Vector2(a.x / b, a.y / b); }
		public static bool operator ==(Vector2 a, Vector2 b) { return a.x == b.x && a.y == b.y; }
		public static bool operator !=(Vector2 a, Vector2 b) { return !(a == b); }
		public override bool Equals(object o) { return o is Vector2 && this == (Vector2)o; }
		public override int GetHashCode() { return x.GetHashCode() ^ (y.GetHashCode() * 397); }
		public override string ToString() { return "(" + Json.Number(x) + ", " + Json.Number(y) + ")"; }
		public double Length() { return Math.Sqrt(x * x + y * y); }
		public double LengthSquared() { return x * x + y * y; }
		public Vector2 Normalized() { double l = Length(); return l == 0 ? new Vector2() : new Vector2(x / l, y / l); }
		public double Dot(Vector2 b) { return x * b.x + y * b.y; }
		public double DistanceTo(Vector2 b) { return (b - this).Length(); }
		public Vector2 DirectionTo(Vector2 b) { return (b - this).Normalized(); }
		public Vector2 Lerp(Vector2 b, double t) { return new Vector2(x + (b.x - x) * t, y + (b.y - y) * t); }
		public double Angle() { return Math.Atan2(y, x); }
		public Vector2 Rotated(double a) { double c = Math.Cos(a), s = Math.Sin(a); return new Vector2(x * c - y * s, x * s + y * c); }
		public static Vector2 Zero { get { return new Vector2(0, 0); } }
		public static Vector2 One { get { return new Vector2(1, 1); } }
		public static Vector2 Up { get { return new Vector2(0, -1); } }
		public static Vector2 Down { get { return new Vector2(0, 1); } }
		public static Vector2 Left { get { return new Vector2(-1, 0); } }
		public static Vector2 Right { get { return new Vector2(1, 0); } }
	}

	public struct Vector3
	{
		public double x, y, z;
		public Vector3(double x, double y, double z) { this.x = x; this.y = y; this.z = z; }
		public static Vector3 operator +(Vector3 a, Vector3 b) { return new Vector3(a.x + b.x, a.y + b.y, a.z + b.z); }
		public static Vector3 operator -(Vector3 a, Vector3 b) { return new Vector3(a.x - b.x, a.y - b.y, a.z - b.z); }
		public static Vector3 operator -(Vector3 a) { return new Vector3(-a.x, -a.y, -a.z); }
		public static Vector3 operator *(Vector3 a, double b) { return new Vector3(a.x * b, a.y * b, a.z * b); }
		public static Vector3 operator *(double a, Vector3 b) { return new Vector3(a * b.x, a * b.y, a * b.z); }
		public static Vector3 operator /(Vector3 a, double b) { return new Vector3(a.x / b, a.y / b, a.z / b); }
		public static bool operator ==(Vector3 a, Vector3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
		public static bool operator !=(Vector3 a, Vector3 b) { return !(a == b); }
		public override bool Equals(object o) { return o is Vector3 && this == (Vector3)o; }
		public override int GetHashCode() { return x.GetHashCode() ^ (y.GetHashCode() * 397) ^ (z.GetHashCode() * 7919); }
		public override string ToString() { return "(" + Json.Number(x) + ", " + Json.Number(y) + ", " + Json.Number(z) + ")"; }
		public double Length() { return Math.Sqrt(x * x + y * y + z * z); }
		public Vector3 Normalized() { double l = Length(); return l == 0 ? new Vector3() : new Vector3(x / l, y / l, z / l); }
		public double Dot(Vector3 b) { return x * b.x + y * b.y + z * b.z; }
		public Vector3 Cross(Vector3 b) { return new Vector3(y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x); }
		public double DistanceTo(Vector3 b) { return (b - this).Length(); }
		public Vector3 Lerp(Vector3 b, double t) { return new Vector3(x + (b.x - x) * t, y + (b.y - y) * t, z + (b.z - z) * t); }
		public static Vector3 Zero { get { return new Vector3(0, 0, 0); } }
		public static Vector3 One { get { return new Vector3(1, 1, 1); } }
		public static Vector3 Up { get { return new Vector3(0, 1, 0); } }
	}

	public struct Color
	{
		public double r, g, b, a;
		public Color(double r, double g, double b, double a) { this.r = r; this.g = g; this.b = b; this.a = a; }
		public Color(double r, double g, double b) { this.r = r; this.g = g; this.b = b; this.a = 1; }
		public Color Lerp(Color o, double t) { return new Color(r + (o.r - r) * t, g + (o.g - g) * t, b + (o.b - b) * t, a + (o.a - a) * t); }
		public override string ToString() { return "(" + Json.Number(r) + ", " + Json.Number(g) + ", " + Json.Number(b) + ", " + Json.Number(a) + ")"; }
		public static Color White { get { return new Color(1, 1, 1, 1); } }
		public static Color Black { get { return new Color(0, 0, 0, 1); } }
		public static Color Red { get { return new Color(1, 0, 0, 1); } }
		public static Color Green { get { return new Color(0, 1, 0, 1); } }
		public static Color Blue { get { return new Color(0, 0, 1, 1); } }
	}

	public struct Rect2
	{
		public Vector2 position, size;
		public Rect2(double x, double y, double w, double h) { position = new Vector2(x, y); size = new Vector2(w, h); }
		public Rect2(Vector2 position, Vector2 size) { this.position = position; this.size = size; }
		public bool HasPoint(Vector2 p) { return p.x >= position.x && p.y >= position.y && p.x < position.x + size.x && p.y < position.y + size.y; }
		public override string ToString() { return "[" + position + ", " + size + "]"; }
	}

	/// <summary>Méthode d'un objet, à relier à un signal : new Callable(this, "_on_pressed").</summary>
	public sealed class Callable
	{
		public readonly long Id;
		public readonly string Method;
		public Callable(Obj target, string method) { Id = target.Id; Method = method; }
		internal Callable(long id, string method) { Id = id; Method = method; }
		public object Call(params object[] args) { return Bridge.Request("call", Id, Method, args); }
	}

	public sealed class Signal
	{
		public readonly long Id;
		public readonly string Name;
		internal Signal(long id, string name) { Id = id; Name = name; }
		public void Connect(Callable callable) { Bridge.Request("call", Id, "connect", new object[] { Name, callable }); }
		public void Emit(params object[] args)
		{
			object[] all = new object[args.Length + 1];
			all[0] = Name;
			Array.Copy(args, 0, all, 1, args.Length);
			Bridge.Request("call", Id, "emit_signal", all);
		}
	}

	/// <summary>Une classe de MEX : NodeScript.Class("Sprite2D").New().</summary>
	public sealed class ClassRef
	{
		public readonly string Name;
		internal ClassRef(string name) { Name = name; }
		public dynamic New() { return Bridge.Request("new", Name); }
		public object Constant(string name) { return Bridge.Request("constant", Name, name); }
		public override string ToString() { return Name; }
	}

	/// <summary>Un objet de MEX. Avec « dynamic » : objet.position, objet.position = v, objet.move_and_slide().</summary>
	public class Obj : DynamicObject
	{
		internal long id;
		internal string cls = "Object";
		public long Id { get { return id; } }
		public object Get(string name) { return Bridge.Request("get", id, name); }
		public T Get<T>(string name) { return (T)Bridge.Convert(Bridge.Request("get", id, name), typeof(T)); }
		public void Set(string name, object value) { Bridge.Request("set", id, name, value); }
		public object Call(string method, params object[] args) { return Bridge.Request("call", id, method, args); }
		public T Call<T>(string method, params object[] args) { return (T)Bridge.Convert(Bridge.Request("call", id, method, args), typeof(T)); }
		public override bool TryGetMember(GetMemberBinder binder, out object result) { result = Bridge.Request("get", id, binder.Name); return true; }
		public override bool TrySetMember(SetMemberBinder binder, object value) { Bridge.Request("set", id, binder.Name, value); return true; }
		public override bool TryInvokeMember(InvokeMemberBinder binder, object[] args, out object result) { result = Bridge.Request("call", id, binder.Name, args); return true; }
		public override bool Equals(object o) { Obj other = o as Obj; return other != null && other.id == id; }
		public override int GetHashCode() { return id.GetHashCode(); }
		public override string ToString() { return "<" + cls + "#" + id.ToString(CultureInfo.InvariantCulture) + ">"; }
	}

	/// <summary>Classe de base des scripts : public class Joueur : NodeScript.</summary>
	public class NodeScript : Obj
	{
		/// <summary>Le nœud qui porte le script : self.position, self.get_node("Nom")...</summary>
		protected dynamic self { get { return this; } }
		protected static dynamic Input { get { return Global("Input"); } }
		public static void Print(params object[] values)
		{
			StringBuilder text = new StringBuilder();
			for (int i = 0; i < values.Length; i++)
			{
				if (i > 0) { text.Append(' '); }
				text.Append(values[i] == null ? "null" : System.Convert.ToString(values[i], CultureInfo.InvariantCulture));
			}
			Bridge.Send("print", text.ToString());
		}
		public static dynamic Global(string name) { return Bridge.Request("global", name); }
		public static dynamic Load(string path) { return Bridge.Request("load", path); }
		public static dynamic New(string className) { return Bridge.Request("new", className); }
		public static ClassRef Class(string name) { return new ClassRef(name); }
		public static bool IsValid(object target) { Obj o = target as Obj; return o != null && true.Equals(Bridge.Request("valid", o.Id)); }
	}

	// JSON ---------------------------------------------------------------------------------
	internal static class Json
	{
		public static string Number(double value)
		{
			if (double.IsNaN(value) || double.IsInfinity(value)) { return "0.0"; }
			string text = value.ToString("R", CultureInfo.InvariantCulture);
			return text.IndexOfAny(new char[] { '.', 'E', 'e' }) < 0 ? text + ".0" : text;
		}

		public static void WriteString(StringBuilder o, string text)
		{
			o.Append('"');
			foreach (char c in text)
			{
				switch (c)
				{
					case '"': o.Append("\\\""); break;
					case '\\': o.Append("\\\\"); break;
					case '\n': o.Append("\\n"); break;
					case '\r': o.Append("\\r"); break;
					case '\t': o.Append("\\t"); break;
					default:
						if (c < ' ') { o.Append("\\u").Append(((int)c).ToString("x4")); } else { o.Append(c); }
						break;
				}
			}
			o.Append('"');
		}

		static void Tag(StringBuilder o, string tag, params double[] values)
		{
			o.Append("{\"").Append(tag).Append("\":[");
			for (int i = 0; i < values.Length; i++) { if (i > 0) { o.Append(','); } o.Append(Number(values[i])); }
			o.Append("]}");
		}

		public static void Write(StringBuilder o, object value)
		{
			if (value == null) { o.Append("null"); }
			else if (value is string) { WriteString(o, (string)value); }
			else if (value is bool) { o.Append((bool)value ? "true" : "false"); }
			else if (value is double) { o.Append(Number((double)value)); }
			else if (value is float) { o.Append(Number(double.Parse(((float)value).ToString("R", CultureInfo.InvariantCulture), CultureInfo.InvariantCulture))); }
			else if (value is decimal) { o.Append(Number((double)(decimal)value)); }
			else if (value is int || value is long || value is short || value is byte || value is uint || value is sbyte || value is ushort) { o.Append(System.Convert.ToInt64(value).ToString(CultureInfo.InvariantCulture)); }
			else if (value is ulong) { o.Append(((ulong)value).ToString(CultureInfo.InvariantCulture)); }
			else if (value is Enum) { o.Append(System.Convert.ToInt64(value).ToString(CultureInfo.InvariantCulture)); }
			else if (value is char) { WriteString(o, value.ToString()); }
			else if (value is Vector2) { Vector2 v = (Vector2)value; Tag(o, "_v2", v.x, v.y); }
			else if (value is Vector3) { Vector3 v = (Vector3)value; Tag(o, "_v3", v.x, v.y, v.z); }
			else if (value is Color) { Color c = (Color)value; Tag(o, "_c", c.r, c.g, c.b, c.a); }
			else if (value is Rect2) { Rect2 r = (Rect2)value; Tag(o, "_r2", r.position.x, r.position.y, r.size.x, r.size.y); }
			else if (value is Obj) { o.Append("{\"_o\":[").Append(((Obj)value).Id.ToString(CultureInfo.InvariantCulture)).Append("]}"); }
			else if (value is Callable) { Callable c = (Callable)value; o.Append("{\"_f\":[").Append(c.Id.ToString(CultureInfo.InvariantCulture)).Append(','); WriteString(o, c.Method); o.Append("]}"); }
			else if (value is Signal) { Signal s = (Signal)value; o.Append("{\"_s\":[").Append(s.Id.ToString(CultureInfo.InvariantCulture)).Append(','); WriteString(o, s.Name); o.Append("]}"); }
			else if (value is ClassRef) { WriteString(o, ((ClassRef)value).Name); }
			else if (value is IDictionary)
			{
				o.Append('{');
				bool first = true;
				foreach (DictionaryEntry entry in (IDictionary)value)
				{
					if (!first) { o.Append(','); }
					first = false;
					WriteString(o, System.Convert.ToString(entry.Key, CultureInfo.InvariantCulture));
					o.Append(':');
					Write(o, entry.Value);
				}
				o.Append('}');
			}
			else if (value is IEnumerable)
			{
				o.Append('[');
				bool first = true;
				foreach (object item in (IEnumerable)value)
				{
					if (!first) { o.Append(','); }
					first = false;
					Write(o, item);
				}
				o.Append(']');
			}
			else { WriteString(o, value.ToString()); }
		}

		public static object Parse(string text) { int pos = 0; return Value(text, ref pos); }

		static void Skip(string t, ref int pos) { while (pos < t.Length && char.IsWhiteSpace(t[pos])) { pos++; } }

		static string String(string t, ref int pos)
		{
			pos++; // guillemet ouvrant
			int start = pos;
			while (t[pos] != '"' && t[pos] != '\\') { pos++; }
			if (t[pos] == '"') { return t.Substring(start, pos++ - start); }
			StringBuilder o = new StringBuilder(t, start, pos - start, pos - start + 32);
			while (t[pos] != '"')
			{
				char c = t[pos++];
				if (c != '\\') { o.Append(c); continue; }
				c = t[pos++];
				switch (c)
				{
					case 'n': o.Append('\n'); break;
					case 'r': o.Append('\r'); break;
					case 't': o.Append('\t'); break;
					case 'b': o.Append('\b'); break;
					case 'f': o.Append('\f'); break;
					case 'u': o.Append((char)int.Parse(t.Substring(pos, 4), NumberStyles.HexNumber)); pos += 4; break;
					default: o.Append(c); break;
				}
			}
			pos++;
			return o.ToString();
		}

		static double D(List<object> list, int index) { return index < list.Count && list[index] != null ? System.Convert.ToDouble(list[index], CultureInfo.InvariantCulture) : 0; }

		static object Tagged(Dictionary<string, object> d)
		{
			if (d.Count != 1) { return d; }
			foreach (KeyValuePair<string, object> entry in d)
			{
				if (entry.Key == "_k") { return new ClassRef((string)entry.Value); }
				List<object> v = entry.Value as List<object>;
				if (v == null) { return d; }
				switch (entry.Key)
				{
					case "_v2": return new Vector2(D(v, 0), D(v, 1));
					case "_v3": return new Vector3(D(v, 0), D(v, 1), D(v, 2));
					case "_c": return new Color(D(v, 0), D(v, 1), D(v, 2), v.Count > 3 ? D(v, 3) : 1);
					case "_r2": return new Rect2(D(v, 0), D(v, 1), D(v, 2), D(v, 3));
					case "_o": return Bridge.Wrap(System.Convert.ToInt64(v[0]), v.Count > 1 ? v[1] as string : null);
					case "_f": return new Callable(System.Convert.ToInt64(v[0]), (string)v[1]);
					case "_s": return new Signal(System.Convert.ToInt64(v[0]), (string)v[1]);
				}
			}
			return d;
		}

		static object Value(string t, ref int pos)
		{
			Skip(t, ref pos);
			char c = t[pos];
			if (c == '"') { return String(t, ref pos); }
			if (c == '{')
			{
				Dictionary<string, object> d = new Dictionary<string, object>();
				pos++;
				Skip(t, ref pos);
				if (t[pos] == '}') { pos++; return d; }
				while (true)
				{
					Skip(t, ref pos);
					string key = String(t, ref pos);
					Skip(t, ref pos);
					pos++; // deux-points
					d[key] = Value(t, ref pos);
					Skip(t, ref pos);
					if (t[pos++] == '}') { return Tagged(d); }
				}
			}
			if (c == '[')
			{
				List<object> list = new List<object>();
				pos++;
				Skip(t, ref pos);
				if (t[pos] == ']') { pos++; return list; }
				while (true)
				{
					list.Add(Value(t, ref pos));
					Skip(t, ref pos);
					if (t[pos++] == ']') { return list; }
				}
			}
			if (c == 't') { pos += 4; return true; }
			if (c == 'f') { pos += 5; return false; }
			if (c == 'n') { pos += 4; return null; }
			int start = pos;
			bool real = false;
			while (pos < t.Length && (char.IsDigit(t[pos]) || t[pos] == '-' || t[pos] == '+' || t[pos] == '.' || t[pos] == 'e' || t[pos] == 'E'))
			{
				if (t[pos] == '.' || t[pos] == 'e' || t[pos] == 'E') { real = true; }
				pos++;
			}
			string number = t.Substring(start, pos - start);
			if (real) { return double.Parse(number, CultureInfo.InvariantCulture); }
			long whole = long.Parse(number, CultureInfo.InvariantCulture);
			if (whole >= int.MinValue && whole <= int.MaxValue) { return (int)whole; }
			return whole;
		}
	}

	// Échanges avec MEX --------------------------------------------------------------------
	internal sealed class PrintWriter : TextWriter
	{
		readonly StringBuilder pending = new StringBuilder();
		public override Encoding Encoding { get { return Encoding.UTF8; } }
		public override void Write(char value)
		{
			if (value == '\n') { Bridge.Send("print", pending.ToString().TrimEnd('\r')); pending.Length = 0; } else { pending.Append(value); }
		}
	}

	public static class Bridge
	{
		static StreamReader input;
		static Stream output;
		static string sourceDir = "";
		static readonly Dictionary<long, NodeScript> instances = new Dictionary<long, NodeScript>();
		static readonly Dictionary<long, Type> scripts = new Dictionary<long, Type>();

		internal static Obj Wrap(long id, string cls)
		{
			NodeScript instance;
			if (instances.TryGetValue(id, out instance)) { return instance; }
			Obj o = new Obj();
			o.id = id;
			if (cls != null) { o.cls = cls; }
			return o;
		}

		internal static void Send(params object[] message)
		{
			StringBuilder o = new StringBuilder();
			Json.Write(o, message);
			o.Append('\n');
			byte[] data = Encoding.UTF8.GetBytes(o.ToString());
			output.Write(data, 0, data.Length);
			output.Flush();
		}

		// Demande quelque chose à MEX et attend la réponse. Pendant l'attente, MEX peut lui-même
		// appeler un script (un signal relié, par exemple) : on le sert puis on continue d'attendre.
		internal static object Request(params object[] message)
		{
			Send(message);
			while (true)
			{
				string line = input.ReadLine();
				if (line == null) { Environment.Exit(0); }
				List<object> reply = (List<object>)Json.Parse(line);
				string kind = (string)reply[0];
				if (kind == "r") { return reply[1]; }
				if (kind == "e") { throw new InvalidOperationException((string)reply[1]); }
				Handle(reply);
			}
		}

		internal static object Convert(object value, Type target)
		{
			if (value == null) { return target.IsValueType ? Activator.CreateInstance(target) : null; }
			if (target == typeof(object) || target.IsInstanceOfType(value)) { return value; }
			if (target.IsEnum) { return Enum.ToObject(target, System.Convert.ToInt64(value)); }
			if (value is IConvertible && (target.IsPrimitive || target == typeof(string) || target == typeof(decimal))) { return System.Convert.ChangeType(value, target, CultureInfo.InvariantCulture); }
			return value;
		}

		// « res://Joueur.cs:12: NullReferenceException: ... » suivi des lignes de la pile du jeu.
		static string Describe(Exception error)
		{
			while (error is TargetInvocationException && error.InnerException != null) { error = error.InnerException; }
			string head = error.GetType().Name + ": " + error.Message;
			List<string> frames = new List<string>();
			string dir = sourceDir.Replace('\\', '/').TrimEnd('/') + "/";
			string first = null;
			// Fichier et ligne viennent des informations de débogage, pas du texte de la pile :
			// ce texte est traduit selon la langue du système (« in ... line », « dans ... ligne »).
			try
			{
				System.Diagnostics.StackFrame[] trace = new System.Diagnostics.StackTrace(error, true).GetFrames();
				foreach (System.Diagnostics.StackFrame frame in trace ?? new System.Diagnostics.StackFrame[0])
				{
					string file = (frame.GetFileName() ?? "").Replace('\\', '/');
					int number = frame.GetFileLineNumber();
					if (dir.Length <= 1 || number <= 0 || !file.StartsWith(dir, StringComparison.OrdinalIgnoreCase) || file.EndsWith("/Pont.cs", StringComparison.OrdinalIgnoreCase)) { continue; }
					string where = "res://" + file.Substring(dir.Length) + ":" + number.ToString(CultureInfo.InvariantCulture);
					MethodBase method = frame.GetMethod();
					string name = method == null ? "" : (method.DeclaringType != null ? method.DeclaringType.Name + "." : "") + method.Name + " ";
					frames.Add("  at " + name + "in " + where);
					if (first == null) { first = where; }
				}
			}
			catch (Exception) { }
			if (first == null)
			{
				// Sans informations de débogage utilisables : on cherche dans le texte de la pile.
				string stack = (error.StackTrace ?? "").Replace('\\', '/');
				foreach (string raw in stack.Split('\n'))
				{
					string line = raw.Trim();
					if (dir.Length > 1 && line.Contains(dir) && !line.Contains(dir + "Pont.cs")) { frames.Add("  " + line.Replace(dir, "res://")); }
				}
				if (frames.Count > 0)
				{
					Match where = Regex.Match(frames[0], @"(res://.+?):(?:\D{0,12}?)(\d+)\s*$");
					if (where.Success) { first = where.Groups[1].Value + ":" + where.Groups[2].Value; }
				}
			}
			if (first != null) { head = first + ": " + head; }
			if (frames.Count > 6) { frames.RemoveRange(6, frames.Count - 6); }
			frames.Insert(0, head);
			return string.Join("\n", frames.ToArray());
		}

		static object LoadScript(long sid, string path)
		{
			string name = Path.GetFileNameWithoutExtension(path.Replace("res://", ""));
			Type found = null;
			foreach (Type type in Assembly.GetExecutingAssembly().GetTypes())
			{
				if (type.Name == name && typeof(NodeScript).IsAssignableFrom(type) && !type.IsAbstract) { found = type; }
			}
			if (found == null) { throw new InvalidOperationException(path + ":1: le fichier doit contenir une classe publique « " + name + " » qui hérite de NodeScript (public class " + name + " : NodeScript)"); }
			scripts[sid] = found;
			SortedDictionary<string, bool> methods = new SortedDictionary<string, bool>(StringComparer.Ordinal);
			for (Type t = found; t != null && t != typeof(NodeScript); t = t.BaseType)
			{
				foreach (MethodInfo method in t.GetMethods(BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly))
				{
					if (!method.IsSpecialName) { methods[method.Name] = true; }
				}
			}
			List<object> exports = new List<object>();
			object sample = Activator.CreateInstance(found);
			foreach (FieldInfo field in found.GetFields(BindingFlags.Public | BindingFlags.Instance))
			{
				if (field.IsDefined(typeof(ExportAttribute), true)) { exports.Add(new object[] { field.Name, field.GetValue(sample) }); }
			}
			List<object> signals = new List<object>();
			foreach (object attribute in found.GetCustomAttributes(typeof(SignalAttribute), true)) { signals.Add(((SignalAttribute)attribute).Name); }
			object[] extends = found.GetCustomAttributes(typeof(ExtendsAttribute), true);
			Dictionary<string, object> description = new Dictionary<string, object>();
			description["extends"] = extends.Length > 0 ? ((ExtendsAttribute)extends[0]).Name : "Node";
			description["methods"] = new List<string>(methods.Keys);
			description["exports"] = exports;
			description["signals"] = signals;
			description["floats"] = false;
			return description;
		}

		static MethodInfo FindMethod(Type type, string name, int count)
		{
			MethodInfo fallback = null;
			foreach (MethodInfo method in type.GetMethods(BindingFlags.Public | BindingFlags.Instance))
			{
				if (method.Name != name) { continue; }
				if (method.GetParameters().Length == count) { return method; }
				fallback = method;
			}
			return fallback;
		}

		static void Handle(List<object> message)
		{
			string kind = (string)message[0];
			try
			{
				if (kind == "call")
				{
					NodeScript instance;
					List<object> args = (List<object>)message[3];
					MethodInfo method = instances.TryGetValue(System.Convert.ToInt64(message[1]), out instance) ? FindMethod(instance.GetType(), (string)message[2], args.Count) : null;
					if (method == null) { Send("err", "méthode introuvable : " + message[2]); return; }
					ParameterInfo[] parameters = method.GetParameters();
					object[] values = new object[parameters.Length];
					for (int i = 0; i < parameters.Length; i++) { values[i] = Convert(i < args.Count ? args[i] : null, parameters[i].ParameterType); }
					Send("ok", method.Invoke(instance, values));
				}
				else if (kind == "getv" || kind == "setv")
				{
					NodeScript instance;
					FieldInfo field = instances.TryGetValue(System.Convert.ToInt64(message[1]), out instance) ? instance.GetType().GetField((string)message[2], BindingFlags.Public | BindingFlags.Instance) : null;
					if (field != null && kind == "setv") { field.SetValue(instance, Convert(message[3], field.FieldType)); }
					Send("ok", field != null && kind == "getv" ? field.GetValue(instance) : null);
				}
				else if (kind == "new")
				{
					Type type;
					if (!scripts.TryGetValue(System.Convert.ToInt64(message[1]), out type)) { Send("err", "script non chargé"); return; }
					NodeScript instance = (NodeScript)Activator.CreateInstance(type);
					instance.id = System.Convert.ToInt64(message[2]);
					instance.cls = (string)message[3];
					instances[instance.id] = instance;
					Send("ok", null);
				}
				else if (kind == "free") { instances.Remove(System.Convert.ToInt64(message[1])); }
				else if (kind == "load") { Send("ok", LoadScript(System.Convert.ToInt64(message[1]), (string)message[2])); }
				else { Send("err", "message inconnu : " + kind); }
			}
			catch (Exception error)
			{
				Send("err", Describe(error));
			}
		}

		public static int Main(string[] args)
		{
			output = Console.OpenStandardOutput();
			for (int i = 0; i < args.Length; i++)
			{
				if (args[i] == "--version")
				{
					byte[] text = Encoding.UTF8.GetBytes("mex-pont cs " + Environment.Version + "\n");
					output.Write(text, 0, text.Length);
					return 0;
				}
				if (args[i] == "--sources" && i + 1 < args.Length) { sourceDir = args[i + 1]; }
			}
			input = new StreamReader(Console.OpenStandardInput(), new UTF8Encoding(false));
			Console.SetOut(new PrintWriter());
			while (true)
			{
				string line = input.ReadLine();
				if (line == null) { break; }
				try { Handle((List<object>)Json.Parse(line)); }
				catch (Exception error) { Send("err", "pont C# : " + error.Message); }
			}
			return 0;
		}
	}
}
