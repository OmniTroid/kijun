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
};

// The lookups the parser asks for (Lookup in Lookup.lean).
enum class Lookup : u8 {
  Unqual,     // unqualified name lookup ([basic.lookup.unqual])
  TypeOnly,   // only types: [basic.lookup.elab]/1, before `::` ([basic.lookup.qual.general]/1),
              // in a base-specifier ([class.derived.general]/2)
  Innermost,  // the innermost scope only ([basic.scope.scope]/4)
  Member,     // qualified lookup in class `cls` and its bases ([class.qual]/1, [class.member.lookup])
  Own,        // the scope of class `cls` alone, its injected-class-name included
};

struct Found {
  enum K : u8 { None, Type, NonType } kind = None;
  TypeId ty = 0;
  bool typedef_ = false;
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
    f.id = id;
    return f;
  }
  bool operator==(const Found& o) const {
    return kind == o.kind && ty == o.ty && typedef_ == o.typedef_ && decl == o.decl && id == o.id &&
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
struct FullMark { Mark m; u32 log, classIdx, enumsDone, classes, enums; };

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
    scopes.push(Scope{ScopeId{0}, Region::Namespace, ClassId{}, false});
  }

  Mark mark() const { return Mark{scopes.n, access.n, any}; }
  FullMark fullMark() const { return FullMark{mark(), log.size(), classIdx.n, enumsDone.n, classes.size(), enums.size()}; }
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
  // The latest declaration of `n` in scope `s`, of a type if `typeOnly`; NONE if none.
  EventId readNames(ScopeId s, Str n, bool typeOnly) const {
    note(Read::mkNames(s, n));
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (e.tag == EventKind::Decl && e.scope == s && e.name == n && (!typeOnly || e.kind.k == Kind::Type))
        return EventId{i - 1};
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
      if (match && (e.kind.k == Kind::Type) == type) out.push(i - 1);
    }
  }
  void enter(Region r, ClassId c = ClassId{}) {
    ScopeRegion sr{r, r == Region::Class || r == Region::Complete ? c : ClassId{}};
    EventId id = add(Event::mkScope(sr, false));
    scopes.push(Scope{ScopeId{id.v}, r, sr.cls, false});
    if (r == Region::Class || r == Region::Complete) access.push(c);
  }
  // Enters again a scope opened earlier, a function parameter scope for the body
  // ([basic.scope.param]/1): no event is committed.
  void reenter(const Scope& s) { scopes.push(s); }
  const Scope& innermost() const { return scopes[scopes.n - 1]; }
  // The block scope of a `for` statement's substatement, or of a function body's compound-statement,
  // whose declarations also conflict with its parent scope's ([basic.scope.block]/1, /2).
  void enterGuarded() {
    ScopeRegion sr{Region::Block, ClassId{}};
    EventId id = add(Event::mkScope(sr, true));
    scopes.push(Scope{ScopeId{id.v}, Region::Block, ClassId{}, true});
  }
  // The scopes after a declarator-id naming a member of class `c` ([basic.scope.class]/1): the
  // classes enclosing it, outermost first, then `c`, each with its access region.
  void inClass(ClassId c, u32 fuel = 1000) {
    if (fuel == 0 || c.v == NONE) return;
    inClass(outerClass(c), fuel - 1);
    enter(Region::Class, c);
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
  bool searchScope(u32 si, Str n, bool typeOnly, Found& out) const {
    const Scope& s = scopes[si];
    EventId d = readNames(s.id, n, typeOnly);
    if (d.v != NONE) {
      out = Found::of(log[d].kind, d);
      out.in = s.id.v;
      return true;
    }
    if (s.region == Region::Class || s.region == Region::Complete) return searchClass(s.cls, n, typeOnly, out);
    return false;
  }
  // A declaration of `n` in the scope `si` alone, its class's own members for a class scope.
  bool inScope(u32 si, Str n, Found& out) const {
    const Scope& s = scopes[si];
    EventId d = readNames(s.id, n, false);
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
  Found classifyFresh(Lookup l, Str n, ClassId c) const {
    Found f;
    switch (l) {
      case Lookup::Unqual:
      case Lookup::TypeOnly:
        for (u32 i = scopes.n; i > 0; i--)
          if (searchScope(i - 1, n, l == Lookup::TypeOnly, f)) return f;
        return Found{};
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
  bool sameContext(const Memo& m, Lookup l, Str n, ClassId c, const QCtx& q) const {
    if (m.l != l || m.c != c || !(m.name == n) || m.any != q.any || m.scopesN != q.scopesN || m.accessN != q.accessN)
      return false;
    if (m.point > end()) return false;
    for (u32 i = 0; i < q.scopesN; i++) {
      const Scope& a = memoScopes[m.scopesFrom + i];
      const Scope& b = q.scopes[i];
      if (a.id != b.id || a.region != b.region || a.cls != b.cls || a.guard != b.guard) return false;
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
  Found classify(Lookup l, Str n, ClassId c = ClassId{}) const { return classifyIn(here(), l, n, c); }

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
  // `Member` and `Own`, which read neither σ nor the class-heads.
  Found classifyAt(u32 p, const ClassId* acc, u32 accN, Lookup l, Str n, ClassId c) const {
    u32 saved = limit;
    limit = p;
    Found f = classifyIn(QCtx{nullptr, 0, acc, accN, false}, l, n, c);
    limit = saved;
    return f;
  }

  // The classification in context `q`, its reuse checked when `check->on`.
  Found classifyIn(const QCtx& q, Lookup l, Str n, ClassId c) const {
    if (!check || !check->on) return classifyFresh(l, n, c);
    Vec<Read> rs;
    reads = &rs;
    Found f = classifyFresh(l, n, c);
    reads = nullptr;
    check->asked++;
    for (u32 i = memo.n; i > 0; i--) {
      Memo& m = memo[i - 1];
      if (!sameContext(m, l, n, c, q)) continue;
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
    Memo m{l, c, n, memoScopes.n, q.scopesN, memoAccess.n, q.accessN, q.any, end(), memoReads.n, rs.n, f};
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
    Found f = classifyFresh(Lookup::Member, n, c);
    if (f.decl.v == NONE) return true;
    return View(*this).memberAccessible(f.decl, f.injected ? Access::Public : declaredAccess(f.decl, n), c);
  }

  // The log in its text form (printLog in Lookup.lean), then the tables of classes and
  // enumerations (Classes.print, Enums.print).
  void printLog(FILE* out) const {
    PrintCx cx{types};
    for (u32 i = 0; i < log.size(); i++) {
      fprintf(out, "%u ", i);
      print(out, log.v[i], log, cx);
      fputc('\n', out);
    }
    print(out, classes, cx);
    print(out, enums, cx);
  }
};

}  // namespace lookup
}  // namespace lang
