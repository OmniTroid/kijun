// The schema generator (DESIGN.md, "Storage: one schema, typed IDs"; "Implementation language":
// a small C++ program, so bootstrapping needs only a C++ compiler). It reads a schema
// (schema/events.schema documents the format) and writes the Lean and C++ definitions of its
// typed IDs, nodes and reads, with each node's constructors and printer and each read's relation
// `matches` to the events that answer it. With --check it writes nothing and fails if either
// file differs from what it would write. The typed IDs go to a module of their own (LEAN-IDS,
// CPP-IDS), below the syntax tree, whose types carry them; the rest to LEAN-OUT and CPP-OUT.
//
//   schemagen [--check] SCHEMA LEAN-IDS LEAN-OUT CPP-IDS CPP-OUT
#include "../support/base.h"

namespace {

[[noreturn]] void fatal(const char* what, Str detail = Str("", 0), u32 line = 0) {
  fprintf(stderr, "schemagen: %s", what);
  if (detail.n) fprintf(stderr, " '%.*s'", (int)detail.n, detail.p);
  if (line) fprintf(stderr, " (line %u)", line);
  fputc('\n', stderr);
  exit(2);
}

bool eq(Str a, const char* b) { return a == Str(b); }

// ---- output ----
struct Out {
  Vec<char> b;
  Out& s(Str x) {
    for (u32 i = 0; i < x.n; i++) b.push(x.p[i]);
    return *this;
  }
  Out& s(const char* z) { return s(Str(z)); }
  // `x` with its first letter upper case (a C++ enumerator or maker name)
  Out& cap(Str x) {
    for (u32 i = 0; i < x.n; i++) b.push(i == 0 && x.p[0] >= 'a' && x.p[0] <= 'z' ? (char)(x.p[0] - 32) : x.p[i]);
    return *this;
  }
};

// ---- the schema ----
struct Type {
  Str name;          // an id, an extern, Bool, Nat or String
  char mod = 0;      // 0, '?' optional, '*' list
  // A list printed only when it is not empty (`TYPE*~`), or an optional printed only when it is
  // present (`TYPE?~`), so that a field added to an alternative leaves the text of every log
  // without it as it was.
  bool omitEmpty = false;
};
struct Field { Str name; Type ty; };
struct Alt { Str name, doc; u32 from, n; };          // fields [from, from+n) of `fields`
struct Key { Str alt; u32 from, n; };                // the read is answered by `alt` events
struct ReadAlt { Str name, doc; u32 from, n, keyFrom, keyN; };
struct Node { Str name, doc; u32 from, n; };          // alternatives of `alts`
struct ReadT { Str name, of, doc; u32 from, n; };     // alternatives of `ralts`
struct Id { Str name, doc; };
struct Extern { Str name, lean, cpp, none, doc; };
// A table of the nodes `node` whose identity is equality of keys, indexed by `id`.
struct Table { Str name, node, id, doc; };

struct Schema {
  Vec<Id> ids;
  Vec<Extern> externs;
  Vec<Node> nodes;
  Vec<Alt> alts;
  Vec<ReadT> reads;
  Vec<ReadAlt> ralts;
  Vec<Field> fields;
  Vec<Key> keys;
  Vec<Str> keyFields;
  Vec<Table> tables;

  const Id* id(Str n) const {
    for (u32 i = 0; i < ids.n; i++)
      if (ids[i].name == n) return &ids[i];
    return nullptr;
  }
  const Extern* ext(Str n) const {
    for (u32 i = 0; i < externs.n; i++)
      if (externs[i].name == n) return &externs[i];
    return nullptr;
  }
  bool known(Str n) const { return id(n) || ext(n) || eq(n, "Bool") || eq(n, "Nat") || eq(n, "String"); }
  const Alt* alt(const Node& nd, Str n) const {
    for (u32 i = 0; i < nd.n; i++)
      if (alts[nd.from + i].name == n) return &alts[nd.from + i];
    return nullptr;
  }
  const Node* node(Str n) const {
    for (u32 i = 0; i < nodes.n; i++)
      if (nodes[i].name == n) return &nodes[i];
    return nullptr;
  }
  // The equality-keyed table whose entries are `node`s, if there is one.
  const Table* tableOf(Str node) const {
    for (u32 i = 0; i < tables.n; i++)
      if (tables[i].node == node) return &tables[i];
    return nullptr;
  }
  const Field* field(const Alt& a, Str n) const {
    for (u32 i = 0; i < a.n; i++)
      if (fields[a.from + i].name == n) return &fields[a.from + i];
    return nullptr;
  }
};

// ---- reading ----
struct Lines {
  Str text;
  u32 at = 0, line = 0;
  bool next(Str& l) {
    if (at >= text.n) return false;
    u32 s = at;
    while (at < text.n && text.p[at] != '\n') at++;
    l = Str(text.p + s, at - s);
    if (at < text.n) at++;
    line++;
    return true;
  }
};

// Splits `l` into the words before ` -- ` and the doc after it.
u32 words(Str l, Str* w, u32 max, Str& doc) {
  doc = Str("", 0);
  u32 n = 0, i = 0;
  while (i < l.n) {
    while (i < l.n && (l.p[i] == ' ' || l.p[i] == '\t')) i++;
    if (i >= l.n) break;
    if (i + 2 <= l.n && l.p[i] == '-' && l.p[i + 1] == '-' && (i + 2 == l.n || l.p[i + 2] == ' ')) {
      u32 d = i + 2;
      while (d < l.n && l.p[d] == ' ') d++;
      doc = Str(l.p + d, l.n - d);
      break;
    }
    u32 s = i;
    while (i < l.n && l.p[i] != ' ' && l.p[i] != '\t') i++;
    if (n == max) fatal("too many words on a line");
    w[n++] = Str(l.p + s, i - s);
  }
  return n;
}

Type parseType(const Schema& sc, Str t, u32 line) {
  Type r;
  if (t.n > 1 && t.p[t.n - 1] == '~' && (t.p[t.n - 2] == '*' || t.p[t.n - 2] == '?')) {
    r.omitEmpty = true;
    t = Str(t.p, t.n - 1);
  }
  r.name = t;
  if (t.n > 0 && (t.p[t.n - 1] == '?' || t.p[t.n - 1] == '*')) {
    r.mod = t.p[t.n - 1];
    r.name = Str(t.p, t.n - 1);
  }
  if (!sc.known(r.name)) fatal("unknown type", r.name, line);
  return r;
}

bool sameType(Type a, Type b) { return a.name == b.name && a.mod == b.mod; }

// `name=value` → value, or fails.
Str attr(Str w, const char* name, u32 line) {
  u32 k = (u32)strlen(name);
  if (w.n <= k + 1 || memcmp(w.p, name, k) != 0 || w.p[k] != '=') fatal("expected an attribute", Str(name), line);
  return Str(w.p + k + 1, w.n - k - 1);
}

void parse(Schema& sc, Str text) {
  Lines ls{text};
  Str l;
  enum { None, InNode, InRead } in = None;
  while (ls.next(l)) {
    if (l.n == 0 || l.p[0] == '#') continue;
    bool indented = l.p[0] == ' ';
    Str w[32], doc;
    u32 n = words(l, w, 32, doc);
    if (n == 0) continue;
    if (!indented) {
      in = None;
      if (eq(w[0], "id") && n == 2) {
        sc.ids.push(Id{w[1], doc});
      } else if (eq(w[0], "extern") && (n == 4 || n == 5)) {
        Extern e{w[1], attr(w[2], "lean", ls.line), attr(w[3], "cpp", ls.line), Str("", 0), doc};
        if (n == 5) e.none = attr(w[4], "none", ls.line);
        sc.externs.push(e);
      } else if (eq(w[0], "node") && n == 2) {
        sc.nodes.push(Node{w[1], doc, sc.alts.n, 0});
        in = InNode;
      } else if (eq(w[0], "table") && n == 6 && eq(w[2], "of") && eq(w[4], "id")) {
        const Node* nd = sc.node(w[3]);
        if (!nd) fatal("a table of an unknown node", w[3], ls.line);
        if (!sc.id(w[5])) fatal("a table indexed by an unknown id", w[5], ls.line);
        if (sc.tableOf(w[3])) fatal("a node with two tables", w[3], ls.line);
        // its keys are compared field by field, so a list (a range of a pool) has no place in one
        for (u32 a = nd->from; a < nd->from + nd->n; a++)
          for (u32 f = 0; f < sc.alts[a].n; f++)
            if (sc.fields[sc.alts[a].from + f].ty.mod == '*') fatal("a list in the key of a table", w[3], ls.line);
        sc.tables.push(Table{w[1], w[3], w[5], doc});
      } else if (eq(w[0], "read") && n == 4 && eq(w[2], "of")) {
        if (!sc.node(w[3])) fatal("a read of an unknown node", w[3], ls.line);
        sc.reads.push(ReadT{w[1], w[3], doc, sc.ralts.n, 0});
        in = InRead;
      } else {
        fatal("cannot read the line", l, ls.line);
      }
      continue;
    }
    if (in == InNode) {
      Node& nd = sc.nodes[sc.nodes.n - 1];
      Alt a{w[0], doc, sc.fields.n, 0};
      for (u32 i = 1; i < n; i++) {
        u32 c = 0;
        while (c < w[i].n && w[i].p[c] != ':') c++;
        if (c == w[i].n) fatal("expected name:type", w[i], ls.line);
        Field f{Str(w[i].p, c), parseType(sc, Str(w[i].p + c + 1, w[i].n - c - 1), ls.line)};
        // a field name means one thing in a node
        for (u32 j = nd.from; j < sc.alts.n; j++)
          if (const Field* g = sc.field(sc.alts[j], f.name))
            if (!sameType(g->ty, f.ty)) fatal("a field with two types", f.name, ls.line);
        sc.fields.push(f);
        a.n++;
      }
      sc.alts.push(a);
      nd.n++;
    } else if (in == InRead) {
      ReadT& rt = sc.reads[sc.reads.n - 1];
      const Node& of = *sc.node(rt.of);
      ReadAlt a{w[0], doc, sc.fields.n, 0, sc.keys.n, 0};
      u32 i = 1;
      for (; i < n && !eq(w[i], "="); i++) {
        u32 c = 0;
        while (c < w[i].n && w[i].p[c] != ':') c++;
        if (c == w[i].n) fatal("expected name:type", w[i], ls.line);
        sc.fields.push(Field{Str(w[i].p, c), parseType(sc, Str(w[i].p + c + 1, w[i].n - c - 1), ls.line)});
        a.n++;
      }
      if (i == n) fatal("a read without the events that answer it", w[0], ls.line);
      // the events: ALT(FIELD, ...) ..., the words split at spaces after commas
      Str rest(w[i + 1].p, (u32)(l.p + l.n - w[i + 1].p));
      if (doc.n) rest.n = (u32)(doc.p - rest.p);
      u32 k = 0;
      while (k < rest.n) {
        while (k < rest.n && rest.p[k] == ' ') k++;
        if (k >= rest.n || rest.p[k] == '-') break;
        u32 s = k;
        while (k < rest.n && rest.p[k] != '(') k++;
        if (k == rest.n) fatal("expected ALT(FIELD, ...)", rest, ls.line);
        Key key{Str(rest.p + s, k - s), sc.keyFields.n, 0};
        const Alt* ev = sc.alt(of, key.alt);
        if (!ev) fatal("not an alternative of the node", key.alt, ls.line);
        k++;
        while (k < rest.n && rest.p[k] != ')') {
          while (k < rest.n && (rest.p[k] == ' ' || rest.p[k] == ',')) k++;
          u32 fs = k;
          while (k < rest.n && rest.p[k] != ',' && rest.p[k] != ')') k++;
          Str fname(rest.p + fs, k - fs);
          const Field* ef = sc.field(*ev, fname);
          if (!ef) fatal("the event has no such field", fname, ls.line);
          // the read's field of the same name, of the same type, is compared with it
          bool found = false;
          for (u32 j = 0; j < a.n; j++)
            if (sc.fields[a.from + j].name == fname) {
              if (!sameType(sc.fields[a.from + j].ty, ef->ty)) fatal("a key field with another type", fname, ls.line);
              found = true;
            }
          if (!found) fatal("a key field the read does not have", fname, ls.line);
          sc.keyFields.push(fname);
          key.n++;
        }
        if (k == rest.n) fatal("expected ')'", rest, ls.line);
        k++;
        sc.keys.push(key);
        a.keyN++;
      }
      if (a.keyN == 0) fatal("a read without the events that answer it", w[0], ls.line);
      sc.ralts.push(a);
      rt.n++;
    } else {
      fatal("an indented line outside a node or read", l, ls.line);
    }
  }
}

// ---- Lean ----
void leanType(const Schema& sc, Out& o, Type t) {
  Str base = t.name;
  if (const Extern* e = sc.ext(t.name)) base = e->lean;
  if (t.mod == '?') o.s("Option ");
  if (t.mod == '*') o.s("List ");
  o.s(base);
}

void leanPrinter(Out& o, Type t) {
  if (t.mod == '?') o.s("(printOption ");
  if (t.mod == '*') o.s("(printList ");
  o.s("print").s(t.name);
  if (t.mod) o.s(")");
}

void leanDoc(Out& o, Str doc, const char* indent) {
  if (doc.n) o.s(indent).s("/-- ").s(doc).s(" -/\n");
}

void leanSum(const Schema& sc, Out& o, Str name, Str doc, const Vec<u32>& altsFrom, u32 n, bool isRead) {
  leanDoc(o, doc, "");
  o.s("inductive ").s(name).s(" where\n");
  for (u32 i = 0; i < n; i++) {
    u32 from, fn;
    Str an, ad;
    if (isRead) { const ReadAlt& a = sc.ralts[altsFrom[0] + i]; from = a.from; fn = a.n; an = a.name; ad = a.doc; }
    else { const Alt& a = sc.alts[altsFrom[0] + i]; from = a.from; fn = a.n; an = a.name; ad = a.doc; }
    leanDoc(o, ad, "  ");
    o.s("  | ").s(an);
    for (u32 j = 0; j < fn; j++) {
      o.s(" (").s(sc.fields[from + j].name).s(" : ");
      leanType(sc, o, sc.fields[from + j].ty);
      o.s(")");
    }
    o.s("\n");
  }
  // the key of a table is compared by equality, which proofs need to be lawful
  o.s(!isRead && sc.tableOf(name) ? "  deriving DecidableEq, Repr\n\n" : "  deriving BEq, Repr\n\n");
  // the printer: the alternative, then each field as name=value
  o.s("def ").s(name).s(".print : ").s(name).s(" → String\n");
  for (u32 i = 0; i < n; i++) {
    u32 from, fn;
    Str an;
    if (isRead) { const ReadAlt& a = sc.ralts[altsFrom[0] + i]; from = a.from; fn = a.n; an = a.name; }
    else { const Alt& a = sc.alts[altsFrom[0] + i]; from = a.from; fn = a.n; an = a.name; }
    o.s("  | .").s(an);
    for (u32 j = 0; j < fn; j++) o.s(" x_").s(sc.fields[from + j].name);
    o.s(" => \"").s(an).s("\"");
    for (u32 j = 0; j < fn; j++) {
      const Field& f = sc.fields[from + j];
      if (f.ty.omitEmpty) {
        o.s(" ++ (if x_").s(f.name).s(f.ty.mod == '?' ? ".isNone" : ".isEmpty").s(" then \"\" else \" ").s(f.name).s("=\" ++ ");
        leanPrinter(o, f.ty);
        o.s(" x_").s(f.name).s(")");
        continue;
      }
      o.s(" ++ \" ").s(f.name).s("=\" ++ ");
      leanPrinter(o, f.ty);
      o.s(" x_").s(f.name);
    }
    o.s("\n");
  }
  o.s("\n");
}

void genLeanIds(const Schema& sc, Out& o) {
  o.s("-- Generated by build/schemagen from schema/events.schema; do not edit.\n");
  o.s("/-! The typed IDs of `schema/events.schema` (DESIGN.md, \"Storage: one schema, typed IDs\"), each an\n");
  o.s("index in a table: a module of their own, below the syntax tree (`Syntax/Ast.lean`), whose types\n");
  o.s("carry the IDs of classes and enumerations. Mirrored by `src/lang/ids.h`, generated from the same\n");
  o.s("schema. -/\n");
  o.s("namespace Cxx.Lookup\n\n");
  for (u32 i = 0; i < sc.ids.n; i++) {
    leanDoc(o, sc.ids[i].doc, "");
    o.s("structure ").s(sc.ids[i].name).s(" where\n  val : Nat\n  deriving DecidableEq, Repr, Hashable\n\n");
    o.s("def print").s(sc.ids[i].name).s(" (i : ").s(sc.ids[i].name).s(") : String := toString i.val\n\n");
  }
  o.s("end Cxx.Lookup\n");
}

// The label of a table's entries in its text form: its ID's name without `Id`, lower case.
void label(Out& o, Str id) {
  u32 n = id.n >= 2 && id.p[id.n - 2] == 'I' && id.p[id.n - 1] == 'd' ? id.n - 2 : id.n;
  for (u32 i = 0; i < n; i++) o.b.push(i == 0 && id.p[0] >= 'A' && id.p[0] <= 'Z' ? (char)(id.p[0] + 32) : id.p[i]);
}

void genLean(const Schema& sc, Out& o) {
  o.s("-- Generated by build/schemagen from schema/events.schema; do not edit.\n");
  o.s("import Cxx.Sema.EventTypes\n");
  o.s("import Cxx.Table\n");
  o.s("/-! The nodes, the equality-keyed tables and the reads of `schema/events.schema` (DESIGN.md,\n");
  o.s("\"Storage: one schema, typed IDs\"), over the typed IDs of `Cxx/Ids.lean`; mirrored by\n");
  o.s("`src/lang/events.h`, which is generated from the same schema. -/\n");
  o.s("namespace Cxx.Lookup\n\n");
  for (u32 i = 0; i < sc.nodes.n; i++) {
    Vec<u32> f;
    f.push(sc.nodes[i].from);
    leanSum(sc, o, sc.nodes[i].name, sc.nodes[i].doc, f, sc.nodes[i].n, false);
    free(f.p);
  }
  // the equality-keyed tables, each an instance of the one table of `Cxx/Table.lean`, about which
  // `Formal/Entities.lean` proves what holds of all of them
  for (u32 i = 0; i < sc.tables.n; i++) {
    const Table& t = sc.tables[i];
    leanDoc(o, t.doc, "");
    o.s("abbrev ").s(t.name).s(" := Array ").s(t.node).s("\n\n");
    o.s("/-- The entry a declaration with key `k` declares, and the table after it: the entry whose key is\n");
    o.s("`k`, or else a new entry at the end (`Table.declare`). -/\n");
    o.s("def ").s(t.name).s(".declare (t : ").s(t.name).s(") (k : ").s(t.node).s(") : ").s(t.name).s(" × ").s(t.id).s(" :=\n");
    o.s("  let r := Table.declare t k\n  (r.1, ⟨r.2⟩)\n\n");
    o.s("/-- The entry whose key is `k`, if there is one (`Table.find?`): what `declare` gives without adding\n");
    o.s("an entry. -/\n");
    o.s("def ").s(t.name).s(".find? (t : ").s(t.name).s(") (k : ").s(t.node).s(") : Option ").s(t.id).s(" :=\n");
    o.s("  (Table.find? t k).map (⟨·⟩)\n\n");
    o.s("/-- The key of entry `i`. -/\n");
    o.s("def ").s(t.name).s(".get? (t : ").s(t.name).s(") (i : ").s(t.id).s(") : Option ").s(t.node).s(" := t[i.val]?\n\n");
    o.s("/-- The table in its text form, one entry a line after its ID, as both implementations print it. -/\n");
    o.s("def ").s(t.name).s(".print (t : ").s(t.name).s(") : String := Table.print \"");
    label(o, t.id);
    o.s("\" ").s(t.node).s(".print t\n\n");
  }
  for (u32 i = 0; i < sc.reads.n; i++) {
    const ReadT& rt = sc.reads[i];
    const Node& of = *sc.node(rt.of);
    Vec<u32> f;
    f.push(rt.from);
    leanSum(sc, o, rt.name, rt.doc, f, rt.n, true);
    free(f.p);
    o.s("/-- Whether the event answers the read: it is of an alternative the read lists, with the read's\n");
    o.s("fields. An event that does not answer a read cannot change its answer (`answer_append` in `Formal/Lookup.lean`). -/\n");
    o.s("def ").s(rt.name).s(".matches : ").s(rt.name).s(" → ").s(rt.of).s(" → Bool\n");
    for (u32 j = 0; j < rt.n; j++) {
      const ReadAlt& ra = sc.ralts[rt.from + j];
      for (u32 k = 0; k < ra.keyN; k++) {
        const Key& key = sc.keys[ra.keyFrom + k];
        const Alt& ev = *sc.alt(of, key.alt);
        o.s("  | .").s(ra.name);
        for (u32 m = 0; m < ra.n; m++) o.s(" r_").s(sc.fields[ra.from + m].name);
        o.s(", .").s(ev.name);
        for (u32 m = 0; m < ev.n; m++) {
          Str fn = sc.fields[ev.from + m].name;
          bool isKey = false;
          for (u32 q = 0; q < key.n; q++) isKey |= sc.keyFields[key.from + q] == fn;
          o.s(isKey ? " e_" : " _");
          if (isKey) o.s(fn);
        }
        o.s(" =>");
        for (u32 q = 0; q < key.n; q++) {
          Str fn = sc.keyFields[key.from + q];
          o.s(q ? " &&" : "").s(" r_").s(fn).s(" == e_").s(fn);
        }
        o.s("\n");
      }
    }
    o.s("  | _, _ => false\n\n");
  }
  o.s("end Cxx.Lookup\n");
}

// ---- C++ ----
void cppType(const Schema& sc, Out& o, Type t) {
  const Extern* e = sc.ext(t.name);
  if (t.mod == '*') {
    o.s("Span");  // a list: a range of the log's pool of that type
    return;
  }
  // an optional ID is the ID, whose `none` is NONE
  if (t.mod == '?' && !(e && e->none.n) && !sc.id(t.name)) fatal("an optional type without a 'none' value in C++", t.name);
  if (e) o.s(e->cpp);
  else if (eq(t.name, "Bool")) o.s("bool");
  else if (eq(t.name, "Nat")) o.s("u32");
  else if (eq(t.name, "String")) o.s("Str");
  else o.s(t.name);
}

// The printer of one value of type `name`: an ID by its index, another type by its printer.
void cppElem(const Schema& sc, Out& o, Str name, Str value) {
  if (sc.id(name)) o.s("printId(f, ").s(value).s(".v)");
  else o.s("print").s(name).s("(f, ").s(value).s(", cx)");
}

void cppPrinter(const Schema& sc, Out& o, Type t, Str value) {
  if (t.mod == '?') {
    o.s("printOption(f, ").s(value).s(sc.id(t.name) ? ".v" : "").s(" != ").s(sc.id(t.name) ? Str("NONE") : sc.ext(t.name)->none).s(", [&] { ");
    cppElem(sc, o, t.name, value);
    o.s("; })");
  } else if (t.mod == '*') {
    Out v;
    v.s("log.pool").s(t.name).s("[i]");
    o.s("printList(f, ").s(value).s(", [&](u32 i) { ");
    cppElem(sc, o, t.name, Str(v.b.p, v.b.n));
    o.s("; })");
    free(v.b.p);
  } else {
    cppElem(sc, o, t.name, value);
  }
}

// The C++ record of a sum type: a tag and one member per distinct field name.
void cppSum(const Schema& sc, Out& o, Str name, Str doc, u32 from, u32 n, bool isRead) {
  o.s("enum class ").s(name).s("Kind : u8 {");
  for (u32 i = 0; i < n; i++) o.s(i ? ", " : " ").cap(isRead ? sc.ralts[from + i].name : sc.alts[from + i].name);
  o.s(" };\n\n");
  if (doc.n) o.s("// ").s(doc).s(".\n");
  o.s("struct ").s(name).s(" {\n  ").s(name).s("Kind tag;\n");
  Vec<Str> seen;
  for (u32 i = 0; i < n; i++) {
    u32 ff = isRead ? sc.ralts[from + i].from : sc.alts[from + i].from;
    u32 fn = isRead ? sc.ralts[from + i].n : sc.alts[from + i].n;
    for (u32 j = 0; j < fn; j++) {
      const Field& f = sc.fields[ff + j];
      bool dup = false;
      for (u32 k = 0; k < seen.n; k++) dup |= seen[k] == f.name;
      if (dup) continue;
      seen.push(f.name);
      o.s("  ");
      cppType(sc, o, f.ty);
      o.s(" ").s(f.name).s("{};\n");
    }
  }
  free(seen.p);
  for (u32 i = 0; i < n; i++) {
    Str an = isRead ? sc.ralts[from + i].name : sc.alts[from + i].name;
    Str ad = isRead ? sc.ralts[from + i].doc : sc.alts[from + i].doc;
    u32 ff = isRead ? sc.ralts[from + i].from : sc.alts[from + i].from;
    u32 fn = isRead ? sc.ralts[from + i].n : sc.alts[from + i].n;
    if (ad.n) o.s("  // ").s(ad).s(".\n");
    o.s("  static ").s(name).s(" mk").cap(an).s("(");
    for (u32 j = 0; j < fn; j++) {
      o.s(j ? ", " : "");
      cppType(sc, o, sc.fields[ff + j].ty);
      o.s(" ").s(sc.fields[ff + j].name);
    }
    o.s(") {\n    ").s(name).s(" x{};\n    x.tag = ").s(name).s("Kind::").cap(an).s(";\n");
    for (u32 j = 0; j < fn; j++) o.s("    x.").s(sc.fields[ff + j].name).s(" = ").s(sc.fields[ff + j].name).s(";\n");
    o.s("    return x;\n  }\n");
  }
  // the key of a table: the same alternative with equal fields (`deriving DecidableEq` in Lean)
  if (!isRead && sc.tableOf(name)) {
    o.s("  bool operator==(const ").s(name).s("& o) const {\n    if (tag != o.tag) return false;\n    switch (tag) {\n");
    for (u32 i = 0; i < n; i++) {
      const Alt& a = sc.alts[from + i];
      o.s("      case ").s(name).s("Kind::").cap(a.name).s(":\n        return");
      for (u32 j = 0; j < a.n; j++) o.s(j ? " && " : " ").s(sc.fields[a.from + j].name).s(" == o.").s(sc.fields[a.from + j].name);
      o.s(a.n ? ";\n" : " true;\n");
    }
    o.s("    }\n    return false;\n  }\n");
  }
  o.s("};\n\n");
}

void cppPrint(const Schema& sc, Out& o, Str name, Str table, u32 from, u32 n, bool isRead) {
  o.s("inline void print(FILE* f, const ").s(name).s("& x, const ").s(table).s("& log, const PrintCx& cx) {\n");
  o.s("  (void)log;\n  (void)cx;\n  switch (x.tag) {\n");
  for (u32 i = 0; i < n; i++) {
    Str an = isRead ? sc.ralts[from + i].name : sc.alts[from + i].name;
    u32 ff = isRead ? sc.ralts[from + i].from : sc.alts[from + i].from;
    u32 fn = isRead ? sc.ralts[from + i].n : sc.alts[from + i].n;
    o.s("    case ").s(name).s("Kind::").cap(an).s(":\n");
    o.s("      fputs(\"").s(an).s("\", f);\n");
    for (u32 j = 0; j < fn; j++) {
      const Field& fd = sc.fields[ff + j];
      const char* in = fd.ty.omitEmpty ? "        " : "      ";
      if (fd.ty.omitEmpty && fd.ty.mod == '?')
        o.s("      if (x.").s(fd.name).s(sc.id(fd.ty.name) ? Str(".v != NONE") : Str(" != ")).s(sc.id(fd.ty.name) ? Str("") : sc.ext(fd.ty.name)->none).s(") {\n");
      else if (fd.ty.omitEmpty) o.s("      if (x.").s(fd.name).s(".n) {\n");
      o.s(in).s("fputs(\" ").s(fd.name).s("=\", f);\n").s(in);
      Out v;
      v.s("x.").s(fd.name);
      cppPrinter(sc, o, fd.ty, Str(v.b.p, v.b.n));
      free(v.b.p);
      o.s(";\n");
      if (fd.ty.omitEmpty) o.s("      }\n");
    }
    o.s("      return;\n");
  }
  o.s("  }\n}\n\n");
}

void genCppIds(const Schema& sc, Out& o) {
  o.s("// Generated by build/schemagen from schema/events.schema; do not edit.\n");
  o.s("// The typed IDs of the schema (DESIGN.md, \"Storage: one schema, typed IDs\"), each an index in a\n");
  o.s("// table, below the syntax tree (lang.h), whose types carry the IDs of classes and enumerations.\n");
  o.s("// Mirrors formal/Cxx/Ids.lean, which is generated from the same schema.\n");
  o.s("#pragma once\n#include \"../support/base.h\"\n\nnamespace lang {\nnamespace lookup {\n\n");
  for (u32 i = 0; i < sc.ids.n; i++) {
    if (sc.ids[i].doc.n) o.s("// ").s(sc.ids[i].doc).s(".\n");
    Str n = sc.ids[i].name;
    o.s("struct ").s(n).s(" {\n  u32 v = 0xffffffffu;\n  bool operator==(").s(n).s(" o) const { return v == o.v; }\n  bool operator!=(")
        .s(n).s(" o) const { return v != o.v; }\n};\n\n");
  }
  o.s("}  // namespace lookup\n}  // namespace lang\n");
}

// The C++ name of the table of a node: its equality-keyed table's, else NODETable.
void tableName(const Schema& sc, Out& o, Str node) {
  if (const Table* t = sc.tableOf(node)) o.s(t->name);
  else o.s(node).s("Table");
}

void genCpp(const Schema& sc, Out& o) {
  o.s("// Generated by build/schemagen from schema/events.schema; do not edit.\n");
  o.s("// The nodes, the equality-keyed tables and the reads of the schema (DESIGN.md, \"Storage: one\n");
  o.s("// schema, typed IDs\"), over the typed IDs of ids.h, mirroring formal/Cxx/Sema/Events.lean, which is\n");
  o.s("// generated from the same schema.\n");
  o.s("#pragma once\n#include \"eventtypes.h\"\n\nnamespace lang {\nnamespace lookup {\n\n");
  for (u32 i = 0; i < sc.nodes.n; i++) {
    if (sc.tableOf(sc.nodes[i].name)) continue;
    Out idn;
    idn.s(sc.nodes[i].name).s("Id");
    if (!sc.id(Str(idn.b.p, idn.b.n))) fatal("a node without a table or an id named after it", sc.nodes[i].name);
    free(idn.b.p);
  }
  for (u32 i = 0; i < sc.nodes.n; i++) cppSum(sc, o, sc.nodes[i].name, sc.nodes[i].doc, sc.nodes[i].from, sc.nodes[i].n, false);
  for (u32 i = 0; i < sc.reads.n; i++) cppSum(sc, o, sc.reads[i].name, sc.reads[i].doc, sc.reads[i].from, sc.reads[i].n, true);
  // the table of each node, indexed by its ID, with the pools of its own lists
  for (u32 i = 0; i < sc.nodes.n; i++) {
    const Node& nd = sc.nodes[i];
    Str nn = nd.name;
    if (const Table* t = sc.tableOf(nn)) {
      if (t->doc.n) o.s("// ").s(t->doc).s(".\n");
      o.s("// Its entries are keys compared by equality (").s(t->name).s(".declare in Events.lean); it only grows,\n");
      o.s("// except that a parse hypothesis that fails drops what it added (`truncate`).\n");
      o.s("struct ").s(t->name).s(" {\n  Vec<").s(nn).s("> v;\n");
      o.s("  u32 size() const { return v.n; }\n");
      o.s("  // The entry whose key is `k`, or else a new entry at the end.\n");
      o.s("  ").s(t->id).s(" declare(const ").s(nn).s("& k) {\n    for (u32 i = 0; i < v.n; i++)\n      if (v[i] == k) return ")
          .s(t->id).s("{i};\n    v.push(k);\n    return ").s(t->id).s("{v.n - 1};\n  }\n");
      o.s("  // The entry whose key is `k`, if there is one, or else NONE: what `declare` gives without adding one.\n");
      o.s("  ").s(t->id).s(" find(const ").s(nn).s("& k) const {\n    for (u32 i = 0; i < v.n; i++)\n      if (v[i] == k) return ")
          .s(t->id).s("{i};\n    return ").s(t->id).s("{};\n  }\n");
      o.s("  const ").s(nn).s("& operator[](").s(t->id).s(" i) const { return v[i.v]; }\n");
      o.s("  void truncate(u32 n) { v.n = n; }\n");
      o.s("};\n\n");
      continue;
    }
    Vec<Str> pools;
    for (u32 a = nd.from; a < nd.from + nd.n; a++)
      for (u32 f = 0; f < sc.alts[a].n; f++) {
        const Field& fd = sc.fields[sc.alts[a].from + f];
        if (fd.ty.mod != '*') continue;
        bool dup = false;
        for (u32 k = 0; k < pools.n; k++) dup |= pools[k] == fd.ty.name;
        if (!dup) pools.push(fd.ty.name);
      }
    o.s("// The table of ").s(nn).s(" nodes, indexed by ").s(nn).s("Id; it only grows, except that a parse hypothesis\n");
    o.s("// that fails drops what it added (`truncate`). Lists are ranges of the pools, which never shrink.\n");
    o.s("struct ").s(nn).s("Table {\n  Vec<").s(nn).s("> v;\n");
    for (u32 k = 0; k < pools.n; k++) {
      o.s("  Vec<");
      cppType(sc, o, Type{pools[k], 0});
      o.s("> pool").s(pools[k]).s(";\n");
    }
    free(pools.p);
    o.s("  u32 size() const { return v.n; }\n");
    o.s("  ").s(nn).s("Id push(const ").s(nn).s("& e) {\n    v.push(e);\n    return ").s(nn).s("Id{v.n - 1};\n  }\n");
    o.s("  const ").s(nn).s("& operator[](").s(nn).s("Id i) const { return v[i.v]; }\n");
    o.s("  void truncate(u32 n) { v.n = n; }\n");
    o.s("};\n\n");
  }
  for (u32 i = 0; i < sc.nodes.n; i++) {
    Out tn;
    tableName(sc, tn, sc.nodes[i].name);
    cppPrint(sc, o, sc.nodes[i].name, Str(tn.b.p, tn.b.n), sc.nodes[i].from, sc.nodes[i].n, false);
    free(tn.b.p);
  }
  // the text form of each equality-keyed table (Classes.print in Events.lean)
  for (u32 i = 0; i < sc.tables.n; i++) {
    const Table& t = sc.tables[i];
    o.s("// The table in its text form, one entry a line after its ID (").s(t.name).s(".print in Events.lean).\n");
    o.s("inline void print(FILE* f, const ").s(t.name).s("& t, const PrintCx& cx) {\n");
    o.s("  for (u32 i = 0; i < t.size(); i++) {\n    fprintf(f, \"");
    label(o, t.id);
    o.s(" %u \", i);\n    print(f, t.v[i], t, cx);\n    fputc('\\n', f);\n  }\n}\n\n");
  }
  for (u32 i = 0; i < sc.reads.n; i++) {
    const ReadT& rt = sc.reads[i];
    const Node& of = *sc.node(rt.of);
    Out tn;
    tableName(sc, tn, rt.of);
    cppPrint(sc, o, rt.name, Str(tn.b.p, tn.b.n), rt.from, rt.n, true);
    free(tn.b.p);
    o.s("// Whether the event answers the read (").s(rt.name).s(".matches in Events.lean).\n");
    o.s("inline bool matches(const ").s(rt.name).s("& r, const ").s(rt.of).s("& e) {\n  switch (r.tag) {\n");
    for (u32 j = 0; j < rt.n; j++) {
      const ReadAlt& ra = sc.ralts[rt.from + j];
      o.s("    case ").s(rt.name).s("Kind::").cap(ra.name).s(":\n      return");
      for (u32 k = 0; k < ra.keyN; k++) {
        const Key& key = sc.keys[ra.keyFrom + k];
        o.s(k ? " ||\n            " : " ").s("(e.tag == ").s(rt.of).s("Kind::").cap(sc.alt(of, key.alt)->name);
        for (u32 q = 0; q < key.n; q++) {
          Str fn = sc.keyFields[key.from + q];
          o.s(" && r.").s(fn).s(" == e.").s(fn);
        }
        o.s(")");
      }
      o.s(";\n");
    }
    o.s("  }\n  return false;\n}\n\n");
  }
  o.s("}  // namespace lookup\n}  // namespace lang\n");
}

bool readAll(const char* path, Str& out) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  Vec<char> b;
  char buf[4096];
  size_t k;
  while ((k = fread(buf, 1, sizeof buf, f)) > 0)
    for (size_t i = 0; i < k; i++) b.push(buf[i]);
  fclose(f);
  out = Str(b.p ? b.p : "", b.n);
  return true;
}

// Writes `o` to `path`, or with `check` compares; true if the file is (now) as generated.
bool emit(const char* path, const Out& o, bool check) {
  Str old;
  bool same = readAll(path, old) && old == Str(o.b.p, o.b.n);
  if (check) {
    if (!same) fprintf(stderr, "schemagen: %s is not what schema/events.schema generates (run make generate)\n", path);
    return same;
  }
  if (same) return true;
  FILE* f = fopen(path, "wb");
  if (!f || fwrite(o.b.p, 1, o.b.n, f) != o.b.n || fclose(f) != 0) fatal("cannot write", Str(path));
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  bool check = argc == 7 && eq(Str(argv[1]), "--check");
  if (argc != 6 && !check) {
    fprintf(stderr, "usage: schemagen [--check] SCHEMA LEAN-IDS LEAN-OUT CPP-IDS CPP-OUT\n");
    return 2;
  }
  char** a = argv + (check ? 2 : 1);
  Str text;
  if (!readAll(a[0], text)) fatal("cannot read", Str(a[0]));
  Schema sc;
  parse(sc, text);
  Out leanIds, lean, cppIds, cpp;
  genLeanIds(sc, leanIds);
  genLean(sc, lean);
  genCppIds(sc, cppIds);
  genCpp(sc, cpp);
  bool ok = emit(a[1], leanIds, check);
  ok = emit(a[2], lean, check) && ok;
  ok = emit(a[3], cppIds, check) && ok;
  ok = emit(a[4], cpp, check) && ok;
  return ok ? 0 : 1;
}
