#pragma once
#include "access.h"
#include "events.h"

// Semantic analysis's declarations and its name lookup ([basic.lookup], [basic.lookup.unqual],
// [basic.lookup.qual], [class.member.lookup] for single inheritance, [basic.scope.hiding]).
// Mirrors formal/Cxx/Sema/Lookup.lean.
//
// The declarations are events of the log (MODEL.md 2.1), whose types schema/events.schema
// generates (events.h): the parser appends one at each point of declaration ([basic.scope.pdecl]),
// and a scope is an event too, so a declaration names the scope it binds its name in. The state is
// the log with the context at the parser's point: the chain of scopes and the access context. The
// log only grows: when a scope ends its declarations stay and the scope leaves the chain (`after`);
// only a parse hypothesis that fails drops what it added (`restore`). A class scope binds no
// names: its names are the members of its class.
//
// Every question the parser asks about a name goes through `classify`, which reads the log only
// through the reads of the schema (`readNames`, `readOwn`, `readCls`), recorded when asked. With
// `checkReuse`, each classification is remembered with what it read, and when the same question
// is asked again in the same context after no event that answers any of those reads, the
// remembered answer must equal the new one (Memo.valid in Lookup.lean, which Formal/Lookup.lean
// proves sufficient); a difference is counted as a mismatch.
namespace lang {
namespace lookup {

// A member of class `cls` ([class.mem.general]/3), and its declaration.
struct Member { ClassId cls; Str name; Kind kind; Access access; EventId id; };
// A scope on the chain: the scope its event opened, with that event's region and guard.
struct Scope {
  ScopeId id;
  Region region;
  ClassId cls;
  bool guard;
  NsId ns{};   // the namespace of a NamedNs scope
};

// The lookups the parser asks for (Lookup in Lookup.lean).
enum class Lookup : u8 {
  Unqual,     // unqualified name lookup ([basic.lookup.unqual])
  TypeOnly,   // only types: [basic.lookup.elab]/1, before `::` ([basic.lookup.qual.general]/1),
              // in a base-specifier ([class.derived.general]/2)
  Innermost,  // the innermost scope only ([basic.scope.scope]/4)
  Member,     // qualified lookup in class `cls` and its bases ([class.qual]/1, [class.member.lookup])
  Own,        // the scope of class `cls` alone, its injected-class-name included
  // Unqualified name lookup of a name followed by `::`, which considers only namespaces and types
  // ([basic.lookup.qual.general]/1).
  Nested,
  // Qualified name lookup in the namespace whose scope is `s` ([namespace.qual]/1, without inline
  // namespaces and using-directives, which the subset does not have): a search of its scope
  // ([basic.lookup.qual.general]/3); InNsNested restricts it to namespaces and types, for a name
  // followed by `::` (/1).
  InNs,
  InNsNested,
  // The search of the namespace whose scope is `s` that argument-dependent lookup makes for a name
  // ([basic.lookup.argdep]/4): every declaration of the name there that does not declare a type,
  // whatever kind the latest has (adl.h).
  FnsIn,
};

// Which declarations a search considers (Want in Lookup.lean): all; only types, in a type-only
// lookup ([basic.lookup.general]/4, [basic.lookup.elab]/1); or only namespaces and types, for a
// name followed by `::` ([basic.lookup.qual.general]/1).
enum class Want : u8 { All, Types, Nested };
inline bool wantOk(Want w, const Kind& k) {
  switch (w) {
    case Want::All: return true;
    case Want::Types: return k.k == Kind::Type;
    case Want::Nested: return k.k == Kind::Type || k.k == Kind::Namespace;
  }
  return true;
}

struct Found {
  enum K : u8 { None, Type, NonType, Namespace } kind = None;
  TypeId ty = 0;
  bool typedef_ = false;
  NsId ns;          // a namespace-name: the namespace and its scope
  ScopeId nsScope;
  // Which declarations of the name in the scope `in` its lookup set holds: those of the found kind,
  // a type or not (0); only those of namespaces, for a search that considers only namespaces and
  // types (2); only those of other non-types, argument-dependent lookup's (1).
  u8 set = 0;
  ClassId decl;               // for a lookup in a class, the class whose scope declares the name
  EventId id;                 // the declaration found ([class.pre]/2: a definition's start for an
                              // injected-class-name)
  bool injected = false;      // an injected-class-name ([class.pre]/2) found as a member
  bool inaccessible = false;  // a member type found through a base class, not accessible as named there
  // The read that found it: the scope of a declaration found by a search in it (NONE for a
  // member); its lookup set is the events that answer that read, or the members of `decl` of the
  // name, of the found kind, up to `id` (Found.decls in Lookup.lean, `lookupSet`).
  u32 in = NONE;
  ClassId naming;             // for a member found in the scope of a class, that class ([class.access.base]/5)
  bool parent = false;        // found by the innermost lookup in the parent of a guarded scope
  // A search in a class scope whose lookup set has an invalid declaration set
  // ([class.member.lookup]/5, /6): kind NonType, no declarations.
  bool ambiguous = false;
  static Found of(Kind k, EventId id) {
    Found f;
    f.kind = (K)k.k;
    f.ty = k.ty;
    f.typedef_ = k.typedef_;
    f.ns = k.ns;
    f.nsScope = k.scope;
    f.id = id;
    return f;
  }
  bool operator==(const Found& o) const {
    return kind == o.kind && ty == o.ty && typedef_ == o.typedef_ && ns == o.ns && nsScope == o.nsScope && set == o.set &&
           decl == o.decl && id == o.id &&
           injected == o.injected && inaccessible == o.inaccessible && in == o.in && naming == o.naming &&
           parent == o.parent && ambiguous == o.ambiguous;
  }
  // [class.member.lookup]/5: the declaration sets of two lookup sets are the same: types by the
  // types they designate (/2), other declarations as the sets of the members of one class
  // (Found.sameDecls in Lookup.lean; the members of the name in one class, of one kind, are one set
  // at a point, those of two classes disjoint).
  bool sameDecls(const Found& o) const {
    if (kind == Type || o.kind == Type) return kind == o.kind && ty == o.ty;
    return kind == o.kind && decl == o.decl;
  }
};

// [class.member.lookup]/6: the message for a search whose declaration set is invalid.
inline void ambiguousMessage(char* buf, u32 cap, Str n) {
  snprintf(buf, cap, "'%.*s' is ambiguous: base class subobjects declare it differently", (int)n.n, n.p);
}

// A lookup set S(N, C) ([class.member.lookup]/2; LSet in Lookup.lean): its subobject set (empty: an
// empty set), whether its declaration set is invalid, and otherwise that set as the search in the
// class that declares the members found it. The subobjects are those of C (Sub), a virtual base
// class's once however many paths reach it ([class.mi]/6). Its owner frees `subs`.
struct LSet {
  Vec<Sub> subs;
  bool invalid = false;
  Found f;
  void release() { free(subs.p); subs = Vec<Sub>{}; }
  bool has(const Sub& s) const {
    for (u32 i = 0; i < subs.n; i++)
      if (subs[i] == s) return true;
    return false;
  }
  // Each subobject of `a` is a base class subobject of one of `b`, subobjects of class `c`.
  static bool allBelow(const AccessView& v, ClassId c, const LSet& a, const LSet& b) {
    for (u32 i = 0; i < a.subs.n; i++) {
      bool below = false;
      for (u32 j = 0; j < b.subs.n && !below; j++) below = v.isBaseSub(c, a.subs[i], b.subs[j]);
      if (!below) return false;
    }
    return true;
  }
  // [class.member.lookup]/5: merging the lookup set `b` of a base class subobject into this one, both
  // sets of subobjects of class `c` (LSet.merge). Takes `b`'s subobjects.
  void merge(const AccessView& v, ClassId c, LSet& b) {
    if (b.subs.n == 0 || allBelow(v, c, b, *this)) { b.release(); return; }
    if (subs.n == 0 || allBelow(v, c, *this, b)) {
      release();
      *this = b;
      b.subs = Vec<Sub>{};
      return;
    }
    if (!invalid && !b.invalid && f.sameDecls(b.f)) f.inaccessible = f.inaccessible && b.f.inaccessible;
    else invalid = true;
    for (u32 i = 0; i < b.subs.n; i++)
      if (!has(b.subs[i])) subs.push(b.subs[i]);
    b.release();
  }
  // /6: the result of the search in class `c`: false if empty.
  bool result(ClassId c, Found& out) const {
    if (subs.n == 0) return false;
    if (invalid) {
      out = Found{};
      out.kind = Found::NonType;
      out.naming = c;
      out.ambiguous = true;
      return true;
    }
    out = f;
    out.naming = c;
    return true;
  }
};

// [class.member.lookup]/3, /4 (lookupSet in Lookup.lean): the lookup set of a name in class `x`:
// what the search in its scope finds (`find(x, f)`), with `x` as the subobject, else the lookup
// sets of its direct base class subobjects merged in turn, in the order of their base-specifiers.
template <class F>
LSet lookupSetOf(const AccessView& v, ClassId x, F& find, u32 fuel = 1000) {
  LSet r;
  if (fuel == 0) return r;
  Found f;
  if (find(x, f)) {
    r.subs.push(Sub{});
    r.f = f;
    return r;
  }
  u32 nb = v.baseCount(x);
  for (u32 i = 0; i < nb; i++) {
    ClassId b = v.baseClass(x, i);
    bool virt = v.isVirtualBase(x, i);
    LSet s = lookupSetOf(v, b, find, fuel - 1);
    for (u32 j = 0; j < s.subs.n; j++) s.subs[j] = AccessView::under(s.subs[j], virt, b, i);
    r.merge(v, x, s);
  }
  return r;
}

// Where the context is at a point (State::after restores to it), and with the log (State::restore).
struct Mark { u32 scopes, access; bool any; };
struct FullMark { Mark m; u32 log, classIdx, enumsDone, classes, enums, namespaces; };

// What a driver asks of the lookup state besides lookups: to check each reuse of a
// classification (--check-reuse), with the counts reported at the end.
struct ReuseCheck {
  bool on = false;
  u32 asked = 0, reused = 0, invalidated = 0, mismatches = 0;
};

struct State {
  Types* types = nullptr;
  EventTable log;
  Vec<Scope> scopes;     // innermost last; [0] is the namespace scope, the log's first event
  Vec<ClassId> access;   // the access context: R occurs in a direct member of these
  bool any = false;      // access is checked again later ([class.access.general]/5)
  // An index of the classes into the log: each class's declaration and the start of its latest
  // definition. It holds nothing the log does not; `restore` cuts it with the log.
  struct ClassIdx { ClassId id; EventId decl, def, done; };
  Vec<ClassIdx> classIdx;
  // The completions of the enumerations ([dcl.enum]/6), likewise an index into the log.
  struct EnumIdx { EnumId id; EventId done; };
  Vec<EnumIdx> enumsDone;
  // The tables of classes and enumerations, entities whose IDs the parser decides from their keys
  // before it stores them (MODEL.md 3, E1; declareClassKey, declareEnumKey). They grow with the log,
  // and `restore` cuts them with it.
  Classes classes;
  Enums enums;
  // The table of named namespaces, whose IDs the parser decides from their keys likewise
  // (introduceNamespace, [namespace.def.general]/2).
  Namespaces namespaces;
  // The reads of the classification being answered, when recorded.
  mutable Vec<Read>* reads = nullptr;
  ReuseCheck* check = nullptr;
  // The end of the log the reads see: all of it for the parser's lookups; the point semantic
  // analysis has reached for the lookups it asks there (classifyAt; upTo in Lookup.lean).
  mutable u32 limit = NONE;
  u32 end() const { return limit < log.size() ? limit : log.size(); }

  void init(Types& t) {
    types = &t;
    ScopeRegion ns{};
    log.push(Event::mkScope(ns, false));
    scopes.push(Scope{ScopeId{0}, Region::Namespace, ClassId{}, false, NsId{}});
  }

  Mark mark() const { return Mark{scopes.n, access.n, any}; }
  FullMark fullMark() const {
    return FullMark{mark(), log.size(), classIdx.n, enumsDone.n, classes.size(), enums.size(), namespaces.size()};
  }
  // After scopes entered since `m` end: the context of `m`; the log keeps what they declared.
  void after(const Mark& m) {
    scopes.n = m.scopes;
    access.n = m.access;
    any = m.any;
  }
  // Drops everything entered since `m`: a hypothesis that failed.
  void restore(const FullMark& m) {
    after(m.m);
    log.truncate(m.log);
    classIdx.n = m.classIdx;
    enumsDone.n = m.enumsDone;
    classes.truncate(m.classes);
    enums.truncate(m.enums);
    namespaces.truncate(m.namespaces);
    for (u32 i = 0; i < classIdx.n; i++)
      if (classIdx[i].done.v != NONE && classIdx[i].done.v >= m.log) classIdx[i].done = EventId{};
    // a definition begun since `m` of a class declared before it
    for (u32 i = 0; i < classIdx.n; i++)
      if (classIdx[i].def.v != NONE && classIdx[i].def.v >= m.log) {
        classIdx[i].def = EventId{};
        for (u32 k = m.log; k > 0; k--)
          if (log.v[k - 1].tag == EventKind::Define && log.v[k - 1].cls == classIdx[i].id) {
            classIdx[i].def = EventId{k - 1};
            break;
          }
      }
    dropMemo(m.log);
  }

  // ---- the reads (Read in Events.lean) ----
  void note(const Read& r) const {
    if (reads) reads->push(r);
  }
  // What the log up to its end says of class `c`: its declaration and the start of its latest
  // definition (ClassRec.ofEvents in Lookup.lean); false if it is not declared there.
  bool readCls(ClassId c, ClassIdx& out) const {
    note(Read::mkCls(c));
    u32 e = end();
    for (u32 i = 0; i < classIdx.n; i++)
      if (classIdx[i].id == c) {
        if (classIdx[i].decl.v >= e) return false;
        out = classIdx[i];
        if (out.def.v != NONE && out.def.v >= e) {
          out.def = EventId{};
          for (u32 k = e; k > 0; k--)
            if (log.v[k - 1].tag == EventKind::Define && log.v[k - 1].cls == c) {
              out.def = EventId{k - 1};
              break;
            }
        }
        if (out.done.v != NONE && out.done.v >= e) out.done = EventId{};
        return true;
      }
    return false;
  }
  // The latest declaration of `n` in scope `s` that `w` considers; NONE if none (declOf).
  EventId readNames(ScopeId s, Str n, Want w) const {
    note(Read::mkNames(s, n));
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (e.tag == EventKind::Decl && e.scope == s && e.name == n && wantOk(w, e.kind)) return EventId{i - 1};
    }
    return EventId{};
  }
  // The latest declaration of `n` in scope `s` that is of something other than a type or a
  // namespace (the search of fnsIn); NONE if none.
  EventId readFns(ScopeId s, Str n) const {
    note(Read::mkNames(s, n));
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (e.tag == EventKind::Decl && e.scope == s && e.name == n && e.kind.k == Kind::NonType) return EventId{i - 1};
    }
    return EventId{};
  }
  // The member `n` declared in class `x` itself.
  bool readOwn(ClassId x, Str n, Member& out) const {
    note(Read::mkMember(x, n));
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (e.tag == EventKind::Member && e.cls == x && e.name == n) {
        out = Member{x, e.name, e.kind, e.access, EventId{i - 1}};
        return true;
      }
    }
    return false;
  }

  bool isUnion(ClassId c) const { ClassIdx r; return readCls(c, r) && log[r.decl].isUnion; }
  bool isFinal(ClassId c) const { ClassIdx r; return readCls(c, r) && r.def.v != NONE && log[r.def].isFinal; }
  // The direct base classes of class `c`, in the order of their base-specifiers, as its `define`
  // event gives them (ClassRec.bases in Lookup.lean).
  u32 baseCount(ClassId c) const {
    ClassIdx r;
    if (!readCls(c, r) || r.def.v == NONE) return 0;
    return log[r.def].bases.n;
  }
  bool baseAt(ClassId c, u32 i, ClassId& b, Access& a) const {
    ClassIdx r;
    if (!readCls(c, r) || r.def.v == NONE || i >= log[r.def].bases.n) return false;
    b = log.poolClassId[log[r.def].bases.from + i];
    a = log.poolAccess[log[r.def].baseAccess.from + i];
    return true;
  }
  // The base-specifier `i` of class `c` contains `virtual` ([class.mi]/4; ClassRec.virtualBases).
  bool baseVirtual(ClassId c, u32 i) const {
    ClassIdx r;
    if (!readCls(c, r) || r.def.v == NONE) return false;
    Span vs = log[r.def].virtualBases;
    for (u32 j = 0; j < vs.n; j++)
      if (log.poolNat[vs.from + j] == i) return true;
    return false;
  }
  ClassId outerClass(ClassId c) const { ClassIdx r; return readCls(c, r) ? log[r.decl].outer : ClassId{}; }
  // The injected-class-name of class `x` ([class.pre]/2) if it is `n`: the start of its definition.
  EventId injectedName(ClassId x, Str n) const {
    ClassIdx r;
    if (!readCls(x, r) || r.def.v == NONE) return EventId{};
    Str name = log[r.decl].name;
    return name.n > 0 && name == n ? r.def : EventId{};
  }
  Span headOf(ClassId c) const {
    ClassIdx r;
    return readCls(c, r) && r.def.v != NONE ? log[r.def].head : Span{};
  }
  Access declaredAccess(ClassId x, Str n) const {
    Member m;
    return readOwn(x, n, m) ? m.access : Access::Public;
  }

  // ---- Entering declarations ----
  EventId add(const Event& e) {
    EventId id = log.push(e);
    if (e.tag == EventKind::ClassDecl) classIdx.push(ClassIdx{e.cls, id, EventId{}, EventId{}});
    if (e.tag == EventKind::Define || e.tag == EventKind::Complete)
      for (u32 i = 0; i < classIdx.n; i++)
        if (classIdx[i].id == e.cls) (e.tag == EventKind::Define ? classIdx[i].def : classIdx[i].done) = id;
    if (e.tag == EventKind::EnumComplete) enumsDone.push(EnumIdx{e.enm, id});
    return id;
  }
  // The ID the next event gets.
  u32 next() const { return log.size(); }
  void declare(Str n, Kind k) { add(Event::mkDecl(scopes[scopes.n - 1].id, n, k)); }
  void declareMember(ClassId c, Access acc, Str n, Kind k) { add(Event::mkMember(c, acc, n, k)); }
  void declareClass(ClassId c, Str n, bool isUnion, ClassId outer = ClassId{}) {
    for (u32 i = 0; i < classIdx.n; i++)
      if (classIdx[i].id == c) return;
    add(Event::mkClassDecl(c, n, isUnion, outer));
  }

  // ---- classes and enumerations as entities (MODEL.md 3; keyHere, declareClassKey in Lookup.lean) ----
  // The key of a class or an enumeration named `n` whose target scope is the innermost scope
  // ([basic.scope.scope]/2): a member of the class whose scope that is ([class.mem.general]/3), or
  // of that namespace or block scope; unnamed (`n` empty), by the event of its first declaration,
  // the next event committed here.
  ClassKey keyHere(Str n) const {
    if (n.n == 0) return ClassKey::mkUnnamed(EventId{next()});
    const Scope& s = innermost();
    if (s.region == Region::Class || s.region == Region::Complete) return ClassKey::mkMember(s.cls, n);
    return ClassKey::mkNamed(s.id, n);
  }
  static EnumKey toEnum(const ClassKey& k) {
    switch (k.tag) {
      case ClassKeyKind::Named: return EnumKey::mkNamed(k.scope, k.name);
      case ClassKeyKind::Member: return EnumKey::mkMember(k.cls, k.name);
      case ClassKeyKind::Unnamed: return EnumKey::mkUnnamed(k.first);
    }
    return EnumKey::mkUnnamed(k.first);
  }
  // The class, or the enumeration, a declaration with key `k` declares.
  ClassId declareClassKey(const ClassKey& k) { return classes.declare(k); }
  EnumId declareEnumKey(const EnumKey& k) { return enums.declare(k); }
  // Whether a class, or an enumeration, has key `k` (classHasKey, enumHasKey in Lookup.lean).
  bool classHasKey(const ClassKey& k) const {
    for (u32 i = 0; i < classes.size(); i++)
      if (classes.v[i] == k) return true;
    return false;
  }
  bool enumHasKey(const EnumKey& k) const {
    for (u32 i = 0; i < enums.size(); i++)
      if (enums.v[i] == k) return true;
    return false;
  }
  // Its definition begins: its direct base classes with the accesses of their base-specifiers,
  // `final`, its injected-class-name, and the access context at its class-head.
  void beginDefinition(ClassId c, const ClassId* bases, const Access* accs, const bool* virt, u32 nb, bool final_) {
    Span bs{log.poolClassId.n, nb};
    for (u32 i = 0; i < nb; i++) log.poolClassId.push(bases[i]);
    Span as{log.poolAccess.n, nb};
    for (u32 i = 0; i < nb; i++) log.poolAccess.push(accs[i]);
    // the indices of the virtual base-specifiers ([class.mi]/4)
    Span vs{log.poolNat.n, 0};
    for (u32 i = 0; i < nb; i++)
      if (virt[i]) { log.poolNat.push(i); vs.n++; }
    // innermost first, as the reference's access context lists them
    Span head{log.poolClassId.n, access.n};
    for (u32 i = access.n; i > 0; i--) log.poolClassId.push(access[i - 1]);
    add(Event::mkDefine(c, bs, as, vs, final_, head));
  }
  // [class.mem.general]/8: complete at the closing brace.
  void complete(ClassId c) { add(Event::mkComplete(c)); }
  // [dcl.enum]/6: an enumeration is complete.
  void completeEnum(EnumId e) { add(Event::mkEnumComplete(e)); }

  // ---- completeness at a point (isComplete, isEnumComplete in Lookup.lean) ----
  // Whether class `c` is complete at point `p`: its `complete` event is in the log before it.
  bool isComplete(ClassId c, u32 p) const {
    for (u32 i = 0; i < classIdx.n; i++)
      if (classIdx[i].id == c) return classIdx[i].done.v != NONE && classIdx[i].done.v < p;
    return false;
  }
  bool isEnumComplete(EnumId e, u32 p) const {
    for (u32 i = 0; i < enumsDone.n; i++)
      if (enumsDone[i].id == e) return enumsDone[i].done.v < p;
    return false;
  }

  // The lookup set of a classification (Found.decls in Lookup.lean): the declarations of the name
  // found in the scope or the class where it was found, of the kind found ([basic.scope.hiding]/2),
  // latest first.
  void lookupSet(const Found& f, Str n, Vec<u32>& out) const {
    if (f.kind == Found::None || f.id.v == NONE) return;
    if (f.injected) { out.push(f.id.v); return; }
    bool type = f.kind == Found::Type;
    for (u32 i = f.id.v + 1; i > 0; i--) {
      const Event& e = log.v[i - 1];
      bool match = f.in != NONE ? e.tag == EventKind::Decl && e.scope.v == f.in && e.name == n
                                : e.tag == EventKind::Member && e.cls == f.decl && e.name == n;
      bool kind = f.set == 1 ? e.kind.k == Kind::NonType
                  : f.set == 2 ? e.kind.k == Kind::Namespace
                               : (e.kind.k == Kind::Type) == type;
      if (match && kind) out.push(i - 1);
    }
  }
  void enter(Region r, ClassId c = ClassId{}) {
    ScopeRegion sr{r, r == Region::Class || r == Region::Complete ? c : ClassId{}, NsId{}};
    EventId id = add(Event::mkScope(sr, false));
    scopes.push(Scope{ScopeId{id.v}, r, sr.cls, false, NsId{}});
    if (r == Region::Class || r == Region::Complete) access.push(c);
  }
  // Enters again a scope opened earlier, a function parameter scope for the body
  // ([basic.scope.param]/1): no event is committed.
  void reenter(const Scope& s) { scopes.push(s); }
  const Scope& innermost() const { return scopes[scopes.n - 1]; }
  // The block scope of a `for` statement's substatement, or of a function body's compound-statement,
  // whose declarations also conflict with its parent scope's ([basic.scope.block]/1, /2).
  void enterGuarded() {
    ScopeRegion sr{Region::Block, ClassId{}, NsId{}};
    EventId id = add(Event::mkScope(sr, true));
    scopes.push(Scope{ScopeId{id.v}, Region::Block, ClassId{}, true, NsId{}});
  }
  // The scopes after a declarator-id naming a member of class `c` ([basic.scope.class]/1): the
  // classes enclosing it, outermost first, then `c`, each with its access region.
  // Then those of the namespaces enclosing them ([basic.scope.namespace]/1, inNamespace), entered
  // first.
  void inClass(ClassId c) {
    ScopeId s = classNsScope(c);
    if (s.v != NONE) inNamespace(s);
    inClasses(c);
  }
  void inClasses(ClassId c, u32 fuel = 1000) {
    if (fuel == 0 || c.v == NONE) return;
    inClasses(outerClass(c), fuel - 1);
    enter(Region::Class, c);
  }

  // ---- namespaces (MODEL.md 2.1, 3; Lookup.lean) ----
  // A named namespace is an entity whose ID the parser decides from its key, the scope of the
  // namespace its definition inhabits and its name ([namespace.def.general]/2). The definition that
  // introduces the name binds it there to a declaration of kind Namespace, which records the
  // namespace and its scope, and opens that scope with the next event; a definition that extends
  // the namespace enters the same scope again without an event ([basic.scope.namespace]/1). The
  // global namespace has no declaration ([basic.namespace.general]/3): its scope is the one the
  // log's first event opens.
  // The region of scope `s`, from the event that opened it (regionOf); false if none.
  bool regionOf(ScopeId s, ScopeRegion& r) const {
    if (s.v >= log.size() || log.v[s.v].tag != EventKind::Scope) return false;
    r = log.v[s.v].region;
    return true;
  }
  // The scope of the namespace `s` and those of the namespaces enclosing it, innermost first, the
  // global scope last (nsScopes); `s` is a namespace scope.
  void nsScopes(ScopeId s, Vec<Scope>& out, u32 fuel = 1000) const {
    for (; fuel > 0; fuel--) {
      ScopeRegion r;
      if (regionOf(s, r) && r.r == Region::NamedNs) {
        out.push(Scope{s, Region::NamedNs, ClassId{}, false, r.ns});
        if (r.ns.v >= namespaces.size()) return;
        s = namespaces[r.ns].scope;
        continue;
      }
      out.push(Scope{s, Region::Namespace, ClassId{}, false, NsId{}});
      return;
    }
  }
  // The innermost namespace scope on the chain.
  Scope innermostNs() const {
    for (u32 i = scopes.n; i > 0; i--)
      if (scopes[i - 1].region == Region::Namespace || scopes[i - 1].region == Region::NamedNs) return scopes[i - 1];
    return Scope{ScopeId{0}, Region::Namespace, ClassId{}, false, NsId{}};
  }
  // Whether the innermost namespace scope of the chain contains the scope of the namespace `s`
  // ([expr.prim.id.qual]/3: a declaration that uses a declarative nested-name-specifier inhabits a
  // scope that contains the entity it redeclares).
  bool encloses(ScopeId s) const {
    Vec<Scope> ss;
    nsScopes(s, ss);
    ScopeId here = innermostNs().id;
    bool r = false;
    for (u32 i = 0; i < ss.n; i++) r |= ss[i].id == here;
    free(ss.p);
    return r;
  }
  // The scopes in which the portion of a declaration after a declarator-id or class-head-name that
  // names a member of the namespace `s` is looked up ([basic.scope.namespace]/1): the scope of `s`,
  // then those of the namespaces enclosing it, up to the innermost namespace scope of the chain,
  // which contains it ([expr.prim.id.qual]/3); each entered again, without an event.
  void inNamespace(ScopeId s) {
    Vec<Scope> ss;
    nsScopes(s, ss);
    ScopeId here = innermostNs().id;
    u32 k = 0;
    while (k < ss.n && ss[k].id != here) k++;
    for (u32 i = k; i > 0; i--) reenter(ss[i - 1]);
    free(ss.p);
  }
  // The namespace scope of class `c`'s key, through the classes it is a member of: the target scope
  // of the outermost of them, if that is a namespace scope (classNsScope); NONE otherwise.
  ScopeId classNsScope(ClassId c, u32 fuel = 1000) const {
    for (; fuel > 0; fuel--) {
      if (c.v == NONE || c.v >= classes.size()) return ScopeId{};
      const ClassKey& k = classes.v[c.v];
      if (k.tag == ClassKeyKind::Member) {
        c = k.cls;
        continue;
      }
      if (k.tag != ClassKeyKind::Named) return ScopeId{};
      ScopeRegion r;
      if (regionOf(k.scope, r) && (r.r == Region::Namespace || r.r == Region::NamedNs)) return k.scope;
      return ScopeId{};
    }
    return ScopeId{};
  }
  // Introduces `n` as a namespace-name into the innermost scope, a namespace scope, and enters the
  // namespace's scope ([namespace.def.general]/2): the namespace of key `named(scope, n)`, the
  // declaration binding `n` to it, then its scope, which the next event opens.
  NsId introduceNamespace(Str n) {
    ScopeId here = innermost().id;
    NsId ns = namespaces.declare(NsKey::mkNamed(here, n));
    add(Event::mkDecl(here, n, Kind::nspace(ns, ScopeId{next() + 1})));
    ScopeRegion sr{Region::NamedNs, ClassId{}, ns};
    EventId id = add(Event::mkScope(sr, false));
    scopes.push(Scope{ScopeId{id.v}, Region::NamedNs, ClassId{}, false, ns});
    return ns;
  }
  // The access regions of a member of class `c` and of the classes enclosing it
  // ([class.access.nest]/1), without their scopes.
  void accessOf(ClassId c) {
    for (u32 fuel = 1000; c.v != NONE && fuel > 0; fuel--, c = outerClass(c)) access.push(c);
  }

  // The classes and the point of use as the access rules see them, R occurring in a direct
  // member of `extra` and its head classes too when given.
  struct View : AccessView {
    const State& s;
    ClassId extra;
    bool useAccess;
    View(const State& st, ClassId x = ClassId{}, bool ctx = true) : s(st), extra(x), useAccess(ctx) {}
    u32 baseCount(ClassId c) const override { return s.baseCount(c); }
    bool baseAt(ClassId c, u32 i, ClassId& b, Access& a) const override { return s.baseAt(c, i, b, a); }
    bool isVirtualBase(ClassId c, u32 i) const override { return s.baseVirtual(c, i); }
    bool any() const override { return useAccess && s.any; }
    u32 inMemberN() const override {
      if (useAccess) return s.access.n;
      return 1 + s.headOf(extra).n;
    }
    ClassId inMember(u32 k) const override {
      if (useAccess) return s.access[k];
      if (k == 0) return extra;
      return s.log.poolClassId[s.headOf(extra).from + k - 1];
    }
    bool isIn(ClassId c) const override {
      if (any()) return true;
      for (u32 i = 0; i < inMemberN(); i++)
        if (inMember(i) == c) return true;
      return false;
    }
  };

  // A search in the scope of class `c` for an unqualified name ([class.member.lookup]/3 to /6): in
  // each class its own members, then its injected-class-name; the lookup sets of its base class
  // subobjects merged where it declares neither. Mirrors searchClass.
  bool searchClass(ClassId c, Str n, bool typeOnly, Found& out) const {
    View v(*this, c, false);
    auto find = [&](ClassId x, Found& f) {
      Member m;
      if (readOwn(x, n, m)) {
        if (typeOnly && m.kind.k != Kind::Type) return false;   // not considered: on to the base classes
        f = Found::of(m.kind, m.id);
        f.decl = x;
        f.naming = c;
        f.inaccessible = m.kind.k == Kind::Type && x != c && !v.memberAccessible(x, m.access, c);
        return true;
      }
      EventId inj = injectedName(x, n);
      if (inj.v == NONE) return false;
      f = Found{};
      f.kind = Found::Type;
      f.ty = types->classT(x);
      f.decl = x;
      f.naming = c;
      f.id = inj;
      f.injected = true;
      f.inaccessible = x != c && !v.memberAccessible(x, Access::Public, c);
      return true;
    };
    LSet set = lookupSetOf(View(*this), c, find);
    bool r = set.result(c, out);
    set.release();
    return r;
  }
  // A search in the scope `si` ([basic.lookup.general]/3).
  // A class scope has no namespaces among its members, so Want::Nested considers its types.
  bool searchScope(u32 si, Str n, Want w, Found& out) const {
    const Scope& s = scopes[si];
    EventId d = readNames(s.id, n, w);
    if (d.v != NONE) {
      out = found(d, s.id, w);
      return true;
    }
    if (s.region == Region::Class || s.region == Region::Complete) return searchClass(s.cls, n, w != Want::All, out);
    return false;
  }
  // The declaration `d` found by a search of scope `s` that considers what `w` does, with its
  // lookup set (declOf).
  Found found(EventId d, ScopeId s, Want w) const {
    Found f = Found::of(log[d].kind, d);
    f.in = s.v;
    if (w == Want::Nested && f.kind == Found::Namespace) f.set = 2;
    return f;
  }
  // A declaration of `n` in the scope `si` alone, its class's own members for a class scope.
  bool inScope(u32 si, Str n, Found& out) const {
    const Scope& s = scopes[si];
    EventId d = readNames(s.id, n, Want::All);
    if (d.v != NONE) {
      out = Found::of(log[d].kind, d);
      out.in = s.id.v;
      return true;
    }
    if (s.region == Region::Class || s.region == Region::Complete) {
      Member m;
      if (readOwn(s.cls, n, m)) {
        out = Found::of(m.kind, m.id);
        out.decl = s.cls;
        out.naming = s.cls;
        return true;
      }
    }
    return false;
  }

  // The classification query (classifyQ in Lookup.lean).
  Found classifyFresh(Lookup l, Str n, ClassId c, ScopeId sc) const {
    Found f;
    switch (l) {
      case Lookup::Unqual:
      case Lookup::TypeOnly:
      case Lookup::Nested: {
        Want w = l == Lookup::Unqual ? Want::All : l == Lookup::TypeOnly ? Want::Types : Want::Nested;
        for (u32 i = scopes.n; i > 0; i--)
          if (searchScope(i - 1, n, w, f)) return f;
        return Found{};
      }
      case Lookup::InNs:
      case Lookup::InNsNested: {
        Want w = l == Lookup::InNs ? Want::All : Want::Nested;
        EventId d = readNames(sc, n, w);
        if (d.v == NONE) return Found{};
        return found(d, sc, w);
      }
      case Lookup::FnsIn: {
        EventId d = readFns(sc, n);
        if (d.v == NONE) return Found{};
        f.kind = Found::NonType;
        f.id = d;
        f.in = sc.v;
        f.set = 1;
        return f;
      }
      case Lookup::Innermost:
        if (scopes.n == 0) return Found{};
        if (inScope(scopes.n - 1, n, f)) return f;
        // [basic.scope.block]/2: and the parent scope of a guarded one
        if (scopes[scopes.n - 1].guard && scopes.n > 1 && inScope(scopes.n - 2, n, f)) {
          f.parent = true;
          return f;
        }
        return Found{};
      case Lookup::Member: {
        auto find = [&](ClassId x, Found& g) {
          Member m;
          if (readOwn(x, n, m)) {
            g = Found::of(m.kind, m.id);
            g.decl = x;
            g.naming = c;
            return true;
          }
          if (x == c) return false;
          EventId inj = injectedName(x, n);
          if (inj.v == NONE) return false;
          g = Found{};
          g.kind = Found::Type;
          g.ty = types->classT(x);
          g.decl = x;
          g.naming = c;
          g.id = inj;
          g.injected = true;
          return true;
        };
        LSet set = lookupSetOf(View(*this), c, find);
        set.result(c, f);
        set.release();
        return f;
      }
      case Lookup::Own: {
        Member m;
        if (readOwn(c, n, m)) {
          f = Found::of(m.kind, m.id);
          f.decl = c;
          f.naming = c;
          return f;
        }
        EventId inj = injectedName(c, n);
        if (inj.v != NONE) {
          f.kind = Found::Type;
          f.ty = types->classT(c);
          f.decl = c;
          f.naming = c;
          f.id = inj;
          f.injected = true;
          return f;
        }
        return Found{};
      }
    }
    return Found{};
  }

  // ---- reuse of classifications (Memo in Lookup.lean), checked when `check->on` ----
  struct Memo {
    Lookup l;
    ClassId c;
    ScopeId sc;
    Str name;
    u32 scopesFrom, scopesN, accessFrom, accessN;
    bool any;
    u32 point;   // the length of the log when it was made
    u32 readsFrom, readsN;
    Found found;
  };
  mutable Vec<Memo> memo;
  mutable Vec<Scope> memoScopes;
  mutable Vec<ClassId> memoAccess;
  mutable Vec<Read> memoReads;

  // The context of a query (QCtx in Lookup.lean, MODEL.md 2.3): σ, α and whether any member can
  // be named; the lookup and the name are the memo's own.
  struct QCtx {
    const Scope* scopes;
    u32 scopesN;
    const ClassId* access;
    u32 accessN;
    bool any;
  };
  QCtx here() const { return QCtx{scopes.p, scopes.n, access.p, access.n, any}; }
  // Whether the memo was made in context `q`, at a point no later than the log's end: Memo.valid
  // compares a memo only with a log that extends the one it was made in.
  bool sameContext(const Memo& m, Lookup l, Str n, ClassId c, ScopeId sc, const QCtx& q) const {
    if (m.l != l || m.c != c || m.sc != sc || !(m.name == n) || m.any != q.any || m.scopesN != q.scopesN || m.accessN != q.accessN)
      return false;
    if (m.point > end()) return false;
    for (u32 i = 0; i < q.scopesN; i++) {
      const Scope& a = memoScopes[m.scopesFrom + i];
      const Scope& b = q.scopes[i];
      if (a.id != b.id || a.region != b.region || a.cls != b.cls || a.guard != b.guard || a.ns != b.ns) return false;
    }
    for (u32 i = 0; i < q.accessN; i++)
      if (memoAccess[m.accessFrom + i] != q.access[i]) return false;
    return true;
  }
  // Memo.valid: no event committed since it was made, up to the log's end, answers a read it made.
  bool stillValid(const Memo& m) const {
    for (u32 i = m.point; i < end(); i++)
      for (u32 k = 0; k < m.readsN; k++)
        if (matches(memoReads[m.readsFrom + k], log.v[i])) return false;
    return true;
  }
  // A hypothesis that failed: what was remembered after its start is forgotten.
  void dropMemo(u32 logN) {
    u32 k = 0;
    for (u32 i = 0; i < memo.n; i++)
      if (memo[i].point <= logN) memo[k++] = memo[i];
    memo.n = k;
  }

  // The single classification query (classify in Lookup.lean).
  Found classify(Lookup l, Str n, ClassId c = ClassId{}, ScopeId sc = ScopeId{}) const { return classifyIn(here(), l, n, c, sc); }

  // The start of the latest definition of class `c` in the log, if it has one.
  // The `complete` event of class `c`, at the closing brace of its definition (Env.afterClass).
  EventId completionOf(ClassId c) const {
    for (u32 i = 0; i < classIdx.n; i++)
      if (classIdx[i].id == c) return classIdx[i].done;
    return EventId{};
  }
  EventId definitionOf(ClassId c) const {
    for (u32 i = 0; i < classIdx.n; i++)
      if (classIdx[i].id == c) return classIdx[i].def;
    return EventId{};
  }
  // The base classes of class `c` that the log up to point `p` gives (viewAt in Lookup.lean).
  u32 baseCountAt(u32 p, ClassId c) const {
    u32 saved = limit;
    limit = p;
    u32 r = baseCount(c);
    limit = saved;
    return r;
  }
  bool baseAtPoint(u32 p, ClassId c, u32 i, ClassId& b, Access& a) const {
    u32 saved = limit;
    limit = p;
    bool r = baseAt(c, i, b, a);
    limit = saved;
    return r;
  }
  bool baseVirtualAt(u32 p, ClassId c, u32 i) const {
    u32 saved = limit;
    limit = p;
    bool r = baseVirtual(c, i);
    limit = saved;
    return r;
  }

  // The classification query semantic analysis asks at point `p` of the log (classifyAt in
  // Lookup.lean): over the log up to `p`, with no scope chain and the access context `acc`. Only
  // `Member`, `Own` and `FnsIn`, which read neither σ nor the class-heads.
  Found classifyAt(u32 p, const ClassId* acc, u32 accN, Lookup l, Str n, ClassId c, ScopeId sc = ScopeId{}) const {
    u32 saved = limit;
    limit = p;
    Found f = classifyIn(QCtx{nullptr, 0, acc, accN, false}, l, n, c, sc);
    limit = saved;
    return f;
  }

  // The classification in context `q`, its reuse checked when `check->on`.
  Found classifyIn(const QCtx& q, Lookup l, Str n, ClassId c, ScopeId sc) const {
    if (!check || !check->on) return classifyFresh(l, n, c, sc);
    Vec<Read> rs;
    reads = &rs;
    Found f = classifyFresh(l, n, c, sc);
    reads = nullptr;
    check->asked++;
    for (u32 i = memo.n; i > 0; i--) {
      Memo& m = memo[i - 1];
      if (!sameContext(m, l, n, c, sc, q)) continue;
      if (stillValid(m)) {
        check->reused++;
        if (!(m.found == f)) {
          check->mismatches++;
          fprintf(stderr, "internal: a reused classification of '%.*s' differs\n", (int)n.n, n.p);
        }
        free(rs.p);
        return f;
      }
      // invalidated by an event since: forget it
      check->invalidated++;
      memo[i - 1] = memo[memo.n - 1];
      memo.n--;
      break;
    }
    Memo m{l, c, sc, n, memoScopes.n, q.scopesN, memoAccess.n, q.accessN, q.any, end(), memoReads.n, rs.n, f};
    for (u32 i = 0; i < q.scopesN; i++) memoScopes.push(q.scopes[i]);
    for (u32 i = 0; i < q.accessN; i++) memoAccess.push(q.access[i]);
    for (u32 i = 0; i < rs.n; i++) memoReads.push(rs[i]);
    memo.push(m);
    free(rs.p);
    return f;
  }

  // Whether member `n` of class `c`, designated in `c`, can be named here ([class.access.base]/5);
  // an injected-class-name is a public member ([class.pre]/2).
  bool memberAccessible(ClassId c, Str n) const {
    Found f = classifyFresh(Lookup::Member, n, c, ScopeId{});
    if (f.decl.v == NONE) return true;
    return View(*this).memberAccessible(f.decl, f.injected ? Access::Public : declaredAccess(f.decl, n), c);
  }

  // The log in its text form (printLog in Lookup.lean), then the tables of namespaces, classes and
  // enumerations (Namespaces.print, Classes.print, Enums.print).
  void printLog(FILE* out) const {
    PrintCx cx{types};
    for (u32 i = 0; i < log.size(); i++) {
      fprintf(out, "%u ", i);
      print(out, log.v[i], log, cx);
      fputc('\n', out);
    }
    print(out, namespaces, cx);
    print(out, classes, cx);
    print(out, enums, cx);
  }
};

}  // namespace lookup
}  // namespace lang
