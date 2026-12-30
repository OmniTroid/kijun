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

// A member of class `cls` ([class.mem.general]/3), and its declaration; or, with `viaUsing`, the
// declaration a member using-declarator of the class names, with the access of the
// using-declarator's member-declaration ([namespace.udecl]/16, [class.access.general]/4; Member in
// Lookup.lean).
struct Member { ClassId cls; Str name; Kind kind; Access access; EventId id; bool viaUsing = false; };
// Where a lookup set's declarations were found (Home in Lookup.lean), as access control needs it: a
// record {cls, NONE} for each class in whose scope they were found, followed by one {cls, id, access}
// for each declaration of the set a member using-declarator of that class names, with its access
// ([class.member.lookup]/2, [class.access.general]/4).
struct HomeRec { ClassId cls; EventId id; Access access; };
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
  // Qualified lookup in class `cls` that considers only types ([basic.lookup.general]/4): the terminal
  // name of an elaborated-type-specifier ([basic.lookup.elab]/2) and a name followed by `::`
  // ([basic.lookup.qual.general]/1) find a member class or enumeration a declaration of another kind
  // of its name hides from Member.
  MemberTypes,
  Own,        // the scope of class `cls` alone, its injected-class-name included
  // Unqualified name lookup of a name followed by `::`, which considers only namespaces and types
  // ([basic.lookup.qual.general]/1).
  Nested,
  // Unqualified name lookup of the namespace-name of a using-directive or a
  // namespace-alias-definition, or of the first name of its nested-name-specifier, which considers
  // only namespace names ([basic.lookup.udir]/1).
  NsName,
  // Qualified name lookup in the namespace whose scope is `s` ([namespace.qual]/1): the searches of
  // its scope and of the scopes of its inline namespace set ([namespace.def.general]/7), and if they
  // find nothing the qualified lookups in the namespaces that the using-directives inhabiting those
  // scopes nominate, each at most once (qualNs). InNsNested restricts them to namespaces and types,
  // for a name followed by `::` ([basic.lookup.qual.general]/1), InNsTypes to types, for the terminal
  // name of an elaborated-type-specifier ([basic.lookup.elab]/2), InNsNs to namespaces, in a
  // using-directive or alias ([basic.lookup.udir]/1) (inNs s w in Lookup.lean).
  InNs,
  InNsNested,
  InNsTypes,
  InNsNs,
  // The declarations nominable in the namespace whose scope is `s` ([basic.scope.scope]/7): the
  // searches of its scope and of those of its inline namespace set, without using-directives; those
  // a qualified declarator-id or class-head-name corresponds to ([dcl.meaning.general]/3,
  // [class.pre]/3), and those a namespace-definition's identifier finds ([namespace.def.general]/2).
  Nominable,
  // The search of the namespace whose scope is `s` that argument-dependent lookup makes for a name
  // ([basic.lookup.argdep]/4): every declaration of the name there that does not declare a type,
  // whatever kind the latest has (adl.h).
  FnsIn,
  // Qualified name lookup in an enumeration whose scope is `s` ([basic.lookup.qual.general]/3): a
  // search of its scope, for a using-declarator that names an enumerator through its enumeration
  // ([namespace.udecl]/1).
  InScope,
  // The enumerators of the enumeration whose scope is `s`, which a using-enum-declaration names, one
  // using-declarator for each ([enum.udecl]/2): every declaration that binds a name in its scope
  // ([basic.scope.enum]/1), in the order of the enumerator-list, as Found.named (Found.enumerators in
  // Lookup.lean, whose names are the events'); the name asked is not read.
  Enumerators,
};

// Which declarations a search considers (Want in Lookup.lean): all; only types, in a type-only
// lookup ([basic.lookup.general]/4, [basic.lookup.elab]/1); only namespaces and types, for a name
// followed by `::` ([basic.lookup.qual.general]/1); or only namespaces, for the namespace-name of a
// using-directive or a namespace-alias-definition and the names of its nested-name-specifier
// ([basic.lookup.udir]/1).
enum class Want : u8 { All, Types, Nested, Ns };
inline bool wantOk(Want w, const Kind& k) {
  switch (w) {
    case Want::All: return true;
    case Want::Types: return k.isType();
    case Want::Nested: return k.isType() || k.isNamespace();
    case Want::Ns: return k.isNamespace();
  }
  return true;
}

// A declaration with its kind (EventId × Kind in Lookup.lean): an element of Found.named and
// Found.via.
struct Named { EventId id; Kind kind; };
inline bool sameKind(const Kind& a, const Kind& b) {
  return a.k == b.k && a.ty == b.ty && a.typedef_ == b.typedef_ && a.cq == b.cq && a.ns == b.ns && a.scope == b.scope;
}

struct Found {
  enum K : u8 { None, Type, NonType, Namespace, NsAlias } kind = None;   // as Kind::K
  TypeId ty = 0;
  bool typedef_ = false;
  bool cq = false;  // a type alias of a const-qualified type (Kind::cq)
  NsId ns;          // a namespace-name: the namespace and its scope
  ScopeId nsScope;
  // Which declarations of the name in the scope `in` its lookup set holds: those of the found kind,
  // a type or not (0); only those of namespaces and namespace aliases, for a search that considers
  // only namespaces (and types) (2); only those of other non-types, argument-dependent lookup's (1).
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
  // ([class.member.lookup]/5, /6): kind NonType, no declarations. Also set with `nsAmbiguous`.
  bool ambiguous = false;
  // The results of two or more searches (of a scope and the namespaces using-directives nominate,
  // [basic.lookup.unqual]/2; of a namespace, its inline namespace set and the namespaces it
  // nominates, [namespace.qual]/1) do not all denote one entity and are not all of declarations
  // that are neither types nor namespaces ([basic.lookup.general]/1; unite): kind NonType, no
  // declarations.
  bool nsAmbiguous = false;
  // The lookup set of a result united from several searches (unite), which spans several scopes:
  // `poolN` declarations from `poolFrom` of `pool` (State::unitedPool), instead of the read `in`.
  const Vec<u32>* pool = nullptr;
  u32 poolFrom = 0, poolN = 0;
  // Every declaration the search found, with its kind, latest first, before the classes and
  // enumerations among them are discarded because of other declarations ([basic.lookup.general]/4):
  // the set a using-declarator names, in which "class and enumeration declarations that would be
  // discarded are merely ignored when checking for ambiguity" ([namespace.udecl]/1); and for the lookup
  // of the declarations a new one corresponds to (Innermost), the class or enumeration of the scope a
  // declaration of another kind hides there, which a declaration of it redeclares
  // ([basic.scope.scope]/4; Parser::hiddenType); `namedN` from `namedFrom` of `npool`
  // (State::namedPool). The class search of a member using-declarator's lookup takes every member it
  // found from the log instead (State::ownNamed).
  // For the lookup of the declarations a new one corresponds to (Innermost), the declarations named
  // by the using-declarators of the innermost scope, which correspond to no declaration
  // ([basic.scope.scope]/4) but may potentially conflict with it ([namespace.udecl]/10): `viaN` from
  // `viaFrom` of `npool` (Found.named, Found.via in Lookup.lean).
  const Vec<Named>* npool = nullptr;
  u32 namedFrom = 0, namedN = 0, viaFrom = 0, viaN = 0;
  // For a search in the scope of a class, where its lookup set was found (Found.homes in Lookup.lean):
  // `homesN` records from `homesFrom` of `hpool` (State::homePool).
  const Vec<HomeRec>* hpool = nullptr;
  u32 homesFrom = 0, homesN = 0;
  const HomeRec& home(u32 i) const { return (*hpool)[homesFrom + i]; }
  const Named& named(u32 i) const { return (*npool)[namedFrom + i]; }
  const Named& via(u32 i) const { return (*npool)[viaFrom + i]; }
  static Found of(Kind k, EventId id) {
    Found f;
    f.kind = (K)k.k;
    f.ty = k.ty;
    f.typedef_ = k.typedef_;
    f.cq = k.cq;
    f.ns = k.ns;
    f.nsScope = k.scope;
    f.id = id;
    return f;
  }
  // A namespace-name was found (Kind.isNamespace): its namespace and scope are `ns` and `nsScope`.
  bool isNamespace() const { return kind == Namespace || kind == NsAlias; }
  bool operator==(const Found& o) const {
    if ((pool != nullptr) != (o.pool != nullptr) || poolN != o.poolN) return false;
    for (u32 i = 0; pool && i < poolN; i++)
      if ((*pool)[poolFrom + i] != (*o.pool)[o.poolFrom + i]) return false;
    if (namedN != o.namedN || viaN != o.viaN) return false;
    for (u32 i = 0; i < namedN; i++)
      if (named(i).id != o.named(i).id || !sameKind(named(i).kind, o.named(i).kind)) return false;
    for (u32 i = 0; i < viaN; i++)
      if (via(i).id != o.via(i).id || !sameKind(via(i).kind, o.via(i).kind)) return false;
    if (homesN != o.homesN) return false;
    for (u32 i = 0; i < homesN; i++)
      if (!(home(i).cls == o.home(i).cls) || home(i).id != o.home(i).id || home(i).access != o.home(i).access) return false;
    return kind == o.kind && ty == o.ty && typedef_ == o.typedef_ && cq == o.cq && ns == o.ns && nsScope == o.nsScope && set == o.set &&
           decl == o.decl && id == o.id &&
           injected == o.injected && inaccessible == o.inaccessible && in == o.in && naming == o.naming &&
           parent == o.parent && ambiguous == o.ambiguous && nsAmbiguous == o.nsAmbiguous;
  }
  // [class.member.lookup]/5: the declaration sets of two lookup sets are the same: types by the
  // types they designate (/2), other declarations as the sets of the members of one class
  // (Found.sameDecls in Lookup.lean; the members of the name in one class, of one kind, are one set
  // at a point, those of two classes disjoint).
  // When a member using-declarator gave either set (`pool`), State::sameDeclsOf compares the sets.
  bool sameDecls(const Found& o) const {
    if (kind == Type || o.kind == Type) return kind == o.kind && ty == o.ty && cq == o.cq;
    return kind == o.kind && decl == o.decl;
  }
  // Whether the kinds of two results denote one entity ([basic.lookup.general]/1) as far as the
  // parser can tell (Kind.sameEntity): two types that are the same type ([dcl.typedef]: a
  // typedef-name denotes its type), two namespace-names of one namespace (an alias denotes its
  // namespace, [namespace.alias]/4).
  bool sameEntity(const Found& o) const {
    if (kind == Type && o.kind == Type) return ty == o.ty && cq == o.cq;
    return isNamespace() && o.isNamespace() && ns == o.ns;
  }
};

// [class.member.lookup]/6: the message for a search whose declaration set is invalid.
inline void ambiguousMessage(char* buf, u32 cap, Str n) {
  snprintf(buf, cap, "'%.*s' is ambiguous: base class subobjects declare it differently", (int)n.n, n.p);
}
// The message for a use of a name whose lookup is ambiguous (Found.ambiguityMessage).
inline void ambiguityMessage(const Found& f, char* buf, u32 cap, Str n) {
  if (f.nsAmbiguous)
    snprintf(buf, cap, "'%.*s' is ambiguous: lookup finds declarations of it that do not denote one entity ([basic.lookup.general]/1)",
             (int)n.n, n.p);
  else ambiguousMessage(buf, cap, n);
}
// [namespace.udecl]/10: the messages for a declaration that potentially conflicts with one a
// using-declaration of its scope names, and for a using-declarator that names one that potentially
// conflicts with a declaration of its scope or with one an earlier using-declaration there names
// (usingConflictMessage, usingNamesConflictMessage, usingPairConflictMessage); /7: for one that names
// a class member that is not an enumerator (usingMemberMessage).
inline void usingConflictMessage(char* buf, u32 cap, Str n) {
  snprintf(buf, cap,
           "'%.*s' is declared in a scope where a using-declaration names a declaration of it that potentially conflicts with this one ([namespace.udecl]/10, [basic.scope.scope]/6)",
           (int)n.n, n.p);
}
inline void usingNamesConflictMessage(char* buf, u32 cap, Str n) {
  snprintf(buf, cap,
           "the using-declarator names a declaration of '%.*s' that potentially conflicts with a declaration of the scope it inhabits ([namespace.udecl]/10, [basic.scope.scope]/6)",
           (int)n.n, n.p);
}
inline void usingPairConflictMessage(char* buf, u32 cap, Str n) {
  snprintf(buf, cap,
           "the using-declarator names a declaration of '%.*s' that potentially conflicts with one an earlier using-declaration of the scope names, and they are not both functions ([namespace.udecl]/10)",
           (int)n.n, n.p);
}
inline void usingMemberMessage(char* buf, u32 cap, Str n) {
  snprintf(buf, cap,
           "a using-declaration that is not a member-declaration names the class member '%.*s', which is not an enumerator ([namespace.udecl]/7)",
           (int)n.n, n.p);
}

// [namespace.udecl]/7 for a using-declarator that names a constructor ([class.qual]/1), at namespace or block
// scope, and /3, /8 for one in a class: the messages (usingCtorMessage, inheritNotDirect, inheritDuplicate in
// Lookup.lean).
inline void usingCtorMessage(char* buf, u32 cap, Str n) {
  snprintf(buf, cap,
           "a using-declaration that is not a member-declaration names the constructors of '%.*s', class members that are not enumerators ([namespace.udecl]/7, [class.qual]/1)",
           (int)n.n, n.p);
}
inline void inheritNotDirect(char* buf, u32 cap, Str n) {
  snprintf(buf, cap,
           "the using-declarator names the constructors of '%.*s', which is not a direct base class of the current class ([namespace.udecl]/3)",
           (int)n.n, n.p);
}
inline void inheritDuplicate(char* buf, u32 cap, Str n) {
  snprintf(buf, cap, "the constructors of '%.*s' are named by two using-declarators that inhabit the same class scope ([namespace.udecl]/8)",
           (int)n.n, n.p);
}

// [namespace.udecl]/1, [over.assign]/1: `operator=` named through a namespace or an enumeration, whose
// search finds no assignment operator (usingAssignNotMember in Lookup.lean).
inline const char* usingAssignNotMember() {
  return "the lookup for the using-declarator finds no declaration of 'operator=': an assignment operator is a non-static member function, which no namespace or enumeration declares ([namespace.udecl]/1, [over.assign]/1)";
}

// [namespace.udecl]/3, /8 and the reference's limit in a class: the messages (memberUsingNotBase,
// memberUsingDuplicate, memberUsingFunctionMessage in Lookup.lean).
inline void memberUsingNotBase(char* buf, u32 cap, Str n) {
  snprintf(buf, cap,
           "the using-declarator names '%.*s', which is not an enumerator, through a nested-name-specifier that does not name a base class of the current class ([namespace.udecl]/3)",
           (int)n.n, n.p);
}
inline void memberUsingDuplicate(char* buf, u32 cap, Str n) {
  snprintf(buf, cap, "a declaration of '%.*s' is named by two using-declarators that inhabit the same class scope ([namespace.udecl]/8)",
           (int)n.n, n.p);
}
// [namespace.udecl]/14 (usingInaccessibleMessage in Lookup.lean).
inline void usingInaccessibleMessage(char* m, u32 cap, Str n) {
  snprintf(m, cap, "the using-declarator names '%.*s', which is not accessible here ([namespace.udecl]/14, [class.access.general]/4)", (int)n.n, n.p);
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
  // `same` compares two declaration sets (State::sameDeclsOf), `unite` unites the homes of two shared
  // ones (State::uniteHomes).
  template <class S, class U>
  void merge(const AccessView& v, ClassId c, LSet& b, S& same, U& unite) {
    if (b.subs.n == 0 || allBelow(v, c, b, *this)) { b.release(); return; }
    if (subs.n == 0 || allBelow(v, c, *this, b)) {
      release();
      *this = b;
      b.subs = Vec<Sub>{};
      return;
    }
    if (!invalid && !b.invalid && same(f, b.f)) {
      f.inaccessible = f.inaccessible && b.f.inaccessible;
      unite(f, b.f);
    } else invalid = true;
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
template <class F, class S, class U>
LSet lookupSetOf(const AccessView& v, ClassId x, F& find, S& same, U& unite, u32 fuel = 1000) {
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
    LSet s = lookupSetOf(v, b, find, same, unite, fuel - 1);
    for (u32 j = 0; j < s.subs.n; j++) s.subs[j] = AccessView::under(s.subs[j], virt, b, i);
    r.merge(v, x, s, same, unite);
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
  // An index of the classes into the log: each class's declaration, the start of its latest
  // definition and its first completion. It holds nothing the log does not; `restore` cuts it with
  // the log.
  struct ClassIdx { ClassId id; EventId decl, def, done; };
  Vec<ClassIdx> classIdx;
  // The completions of the enumerations ([dcl.enum]/6), likewise an index into the log.
  struct EnumIdx { EnumId id; EventId done; };
  Vec<EnumIdx> enumsDone;
  // The lookup sets of results united from several searches (unite; Found::pool): it only grows.
  mutable Vec<u32> unitedPool;
  // The declarations with their kinds that results hold as Found.named and Found.via (Found::npool):
  // it only grows.
  mutable Vec<Named> namedPool;
  // The homes that results of searches in class scopes hold (Found::hpool): it only grows.
  mutable Vec<HomeRec> homePool;
  // The tables of classes and enumerations, entities whose IDs the parser decides from their keys
  // before it stores them (MODEL.md 3, E1; declareClassKey, declareEnumKey). They grow with the log,
  // and `restore` cuts them with it.
  Classes classes;
  Enums enums;
  // The table of namespaces other than the global one, whose IDs the parser decides from their keys
  // likewise (introduceNamespace, introduceUnnamed; [namespace.def.general]/2, [namespace.unnamed]/1).
  Namespaces namespaces;
  // The declarations of the members of anonymous unions, by their events, in increasing order
  // ([class.union.anon]/1): a class or an enumeration of the name of one corresponds to it and
  // potentially conflicts with it ([basic.scope.scope]/4, /6); the log records them as declarations
  // of non-types only (State.anonMembers in Lookup.lean). `restore` cuts it with the log.
  Vec<EventId> anonMembers;
  bool isAnonMember(EventId e) const {
    for (u32 i = 0; i < anonMembers.n; i++)
      if (anonMembers[i] == e) return true;
    return false;
  }
  // The declarations of member functions, by their events, in increasing order: [namespace.udecl]/8 for
  // a member function is semantic analysis's, after /11's hiding (S32); the parser checks it for every
  // other declaration (State.memberFns in Lookup.lean). `restore` cuts it with the log.
  Vec<EventId> memberFns;
  bool isMemberFn(EventId e) const {
    for (u32 i = 0; i < memberFns.n; i++)
      if (memberFns[i] == e) return true;
    return false;
  }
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
    while (anonMembers.n > 0 && anonMembers[anonMembers.n - 1].v >= m.log) anonMembers.n--;
    while (memberFns.n > 0 && memberFns[memberFns.n - 1].v >= m.log) memberFns.n--;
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
  // The declarations among the events that answer `.names s n` that `w` considers, latest first,
  // each with its kind (declsOf): the declarations of the name in the scope and, if `replace`, for
  // each using-declarator binding it there, the declaration it names, which a single search replaces
  // it by ([basic.lookup.general]/3), each declaration once (`using A::x; using A::x;` name one, and
  // a declaration of the scope a using-declarator there names is found once). Without `replace` the
  // using-declarators are left out: for the declarations a new declaration corresponds to, which a
  // using-declarator never is ([basic.scope.scope]/4), and for those nominable in a namespace, which
  // a declaration a using-declarator names is not unless the namespace is its target scope
  // ([basic.scope.scope]/7). Appended to namedPool; whether a using-declarator gave one (`replaced`);
  // with `via`, the declarations named by the using-declarators, latest first, each once, appended
  // to it (usingTargets).
  void readNames(ScopeId s, Str n, Want w, bool replace, bool& replaced, Vec<Named>* via = nullptr) const {
    note(Read::mkNames(s, n));
    u32 from = namedPool.n;
    replaced = false;
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (!(e.scope == s) || !(e.name == n)) continue;
      if (e.tag == EventKind::UsingDecl && via) {
        bool seen = false;
        for (u32 k = 0; k < via->n && !seen; k++) seen = (*via)[k].id == e.target;
        if (!seen) via->push(Named{e.target, e.kind});
      }
      EventId id;
      if (e.tag == EventKind::Decl) id = EventId{i - 1};
      else if (e.tag == EventKind::UsingDecl && replace) id = e.target;
      else continue;
      if (!wantOk(w, e.kind)) continue;
      bool seen = false;
      for (u32 k = from; k < namedPool.n && !seen; k++) seen = namedPool[k].id == id;
      if (seen) continue;
      replaced |= e.tag == EventKind::UsingDecl;
      namedPool.push(Named{id, e.kind});
    }
  }
  // The latest declaration among the events that answer `.names s n` that `w` considers, with the
  // lookup set ([basic.lookup.general]/3, /4; declOf): the declarations readNames gives, those of
  // types discarded if any other is found, so a class or an enumeration is hidden by a variable, a
  // function or an enumerator ([basic.lookup.general]/4); all of them as Found.named. Without a
  // using-declarator among them the lookup set is the events of the scope's declarations of the
  // found kind, a type or not, up to the one found (`in`, `set`; lookupSet), else in the pool.
  bool declOf(ScopeId s, Str n, Want w, bool replace, Found& out, Vec<Named>* via = nullptr) const {
    u32 from = namedPool.n;
    bool replaced;
    readNames(s, n, w, replace, replaced, via);
    if (namedPool.n == from) return false;
    bool anyNonType = false;
    for (u32 k = from; k < namedPool.n; k++) anyNonType |= !namedPool[k].kind.isType();
    u32 h = from;
    while (anyNonType && namedPool[h].kind.isType()) h++;
    out = Found::of(namedPool[h].kind, namedPool[h].id);
    out.in = s.v;
    out.npool = &namedPool;
    out.namedFrom = from;
    out.namedN = namedPool.n - from;
    if (replaced) {
      out.pool = &unitedPool;
      out.poolFrom = unitedPool.n;
      for (u32 k = from; k < namedPool.n; k++)
        if (!anyNonType || !namedPool[k].kind.isType()) unitedPool.push(namedPool[k].id.v);
      out.poolN = unitedPool.n - out.poolFrom;
    } else if ((w == Want::Nested || w == Want::Ns) && out.isNamespace()) {
      out.set = 2;
    }
    return true;
  }
  // The declarations of `n` in scope `s` that are of something other than a type or a namespace,
  // latest first, each once (the search of fnsIn), a using-declarator replaced by the declarations it
  // names ([basic.lookup.general]/3); false if none. Without a using-declarator among them the lookup
  // set is the events of the scope's such declarations up to the latest (`in`, `set` 1; lookupSet),
  // else in the pool.
  bool readFns(ScopeId s, Str n, Found& out) const {
    note(Read::mkNames(s, n));
    u32 from = unitedPool.n;
    bool replaced = false;
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (!(e.scope == s) || !(e.name == n) || e.kind.k != Kind::NonType) continue;
      EventId id;
      if (e.tag == EventKind::Decl) id = EventId{i - 1};
      else if (e.tag == EventKind::UsingDecl) id = e.target;
      else continue;
      bool seen = false;
      for (u32 k = from; k < unitedPool.n && !seen; k++) seen = unitedPool[k] == id.v;
      if (seen) continue;
      replaced |= e.tag == EventKind::UsingDecl;
      unitedPool.push(id.v);
    }
    if (unitedPool.n == from) return false;
    out = Found{};
    out.kind = Found::NonType;
    out.id = EventId{unitedPool[from]};
    out.in = s.v;
    out.set = 1;
    if (replaced) {
      out.pool = &unitedPool;
      out.poolFrom = from;
      out.poolN = unitedPool.n - from;
    } else {
      unitedPool.n = from;
    }
    return true;
  }
  // The using-directives that inhabit scope `s`, latest first, by their events (directivesOf over
  // the read `.directives s`): what each nominates, the scopes that contain it, and whether it is
  // the directive of an inline namespace ([basic.lookup.unqual]/1, [namespace.def.general]/6).
  void readDirectives(ScopeId s, Vec<u32>& out) const {
    note(Read::mkDirectives(s));
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (e.tag == EventKind::UsingDirective && e.scope == s) out.push(i - 1);
    }
  }
  // The member `n` declared in class `x` itself that a search finds (memberOf, readOwn in Lookup.lean):
  // the latest of its lookup set, after [basic.lookup.general]/4 (keptMembers): the latest member that
  // is not a type if there is one, classes and enumerations being discarded, else the latest type;
  // with `typeOnly`, only types are considered.
  bool readOwn(ClassId x, Str n, Member& out, bool typeOnly = false) const {
    note(Read::mkMember(x, n));
    bool found = false;
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (!(e.cls == x) || !(e.name == n)) continue;
      Member m;
      if (e.tag == EventKind::Member) m = Member{x, e.name, e.kind, e.access, EventId{i - 1}};
      // a member using-declarator, replaced by the declaration it names ([basic.lookup.general]/3)
      else if (e.tag == EventKind::MemberUsing) m = Member{x, e.name, e.kind, e.access, e.target, true};
      else continue;
      bool type = m.kind.k == Kind::Type;
      if (typeOnly && !type) continue;
      if (!type) {
        out = m;
        return true;
      }
      if (!found) out = m;
      found = true;
    }
    return found;
  }
  // Whether the member using-declarator event `i` names a declaration a later one of its class and name
  // names: the search gives each declaration once, the latest using-declarator's (onceEach in
  // Lookup.lean; [basic.lookup.general]/3, [namespace.udecl]/8 after /11's hiding, S32).
  bool namedLater(u32 i) const {
    const Event& e = log.v[i];
    for (u32 j = i + 1; j < end(); j++) {
      const Event& o = log.v[j];
      if (o.tag == EventKind::MemberUsing && o.cls == e.cls && o.name == e.name && o.target == e.target) return true;
    }
    return false;
  }
  // Every member of `n` in class `x` itself, latest first, with its kind, a member using-declarator
  // replaced by the declaration it names, before the discarding of [basic.lookup.general]/4
  // (Found.named of a class search in Lookup.lean); with `own`, only the class's own members.
  void ownNamed(ClassId x, Str n, Vec<Named>& out, bool own = false) const {
    note(Read::mkMember(x, n));
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (!(e.cls == x) || !(e.name == n)) continue;
      if (e.tag == EventKind::Member) out.push(Named{EventId{i - 1}, e.kind});
      else if (e.tag == EventKind::MemberUsing && !own && !namedLater(i - 1)) out.push(Named{e.target, e.kind});
    }
  }
  // The lookup set of `n` in class `x` itself and its home (readOwnSet in Lookup.lean): the member `m`
  // found (readOwn), and `f` with what it found, its class `x` and its home (homeOf); the set is the
  // members of the found kind, a type or not ([basic.lookup.general]/4: if a member that is not a type
  // is found, those that are types are discarded); if a member using-declarator gives any declaration
  // of the set, the set in the pool (lookupSet). With `typeOnly`, only types are considered.
  bool readOwnSet(ClassId x, Str n, Member& m, Found& f, bool typeOnly = false) const {
    if (!readOwn(x, n, m, typeOnly)) return false;
    f = Found::of(m.kind, m.id);
    f.decl = x;
    f.hpool = &homePool;
    f.homesFrom = homePool.n;
    homePool.push(HomeRec{x, EventId{}, Access::Public});
    bool type = m.kind.k == Kind::Type, any = false;
    for (u32 i = end(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (e.tag == EventKind::MemberUsing && e.cls == x && e.name == n && (e.kind.k == Kind::Type) == type &&
          !namedLater(i - 1)) {
        homePool.push(HomeRec{x, e.target, e.access});
        any = true;
      }
    }
    f.homesN = homePool.n - f.homesFrom;
    if (any) {
      f.pool = &unitedPool;
      f.poolFrom = unitedPool.n;
      for (u32 i = end(); i > 0; i--) {
        const Event& e = log.v[i - 1];
        if (!(e.cls == x) || !(e.name == n) || (e.kind.k == Kind::Type) != type) continue;
        if (e.tag == EventKind::Member) unitedPool.push(i - 1);
        else if (e.tag == EventKind::MemberUsing && !namedLater(i - 1)) unitedPool.push(e.target.v);
      }
      f.poolN = unitedPool.n - f.poolFrom;
    }
    return true;
  }
  // [class.member.lookup]/5: whether the declaration sets of two lookup sets of `n` are the same
  // (Found.sameDecls): types by the types they designate; other declarations as sets, which differ for
  // two classes unless a member using-declarator gave one of them.
  bool sameDeclsOf(const Found& a, const Found& b, Str n) const {
    if (a.kind == Found::Type || b.kind == Found::Type || (!a.pool && !b.pool)) return a.sameDecls(b);
    Vec<u32> x, y;
    lookupSet(a, n, x);
    lookupSet(b, n, y);
    bool same = true;
    for (u32 i = 0; i < x.n && same; i++) {
      bool in = false;
      for (u32 j = 0; j < y.n && !in; j++) in = x[i] == y[j];
      same = in;
    }
    for (u32 j = 0; j < y.n && same; j++) {
      bool in = false;
      for (u32 i = 0; i < x.n && !in; i++) in = x[i] == y[j];
      same = in;
    }
    free(x.p);
    free(y.p);
    return same;
  }
  // The homes of a shared declaration set ([class.member.lookup]/5): those of `a`, then those of `b`
  // that `a` does not have (LSet.merge).
  void uniteHomes(Found& a, const Found& b) const {
    if (b.homesN == 0) return;
    u32 from = homePool.n;
    for (u32 i = 0; i < a.homesN; i++) homePool.push(a.home(i));
    // each home is its record {cls, NONE} and the records after it of the same class
    u32 i = 0;
    while (i < b.homesN) {
      u32 j = i + 1;
      while (j < b.homesN && b.home(j).id.v != NONE) j++;
      // whether `a` has this home: the same class with the same records
      bool has = false;
      for (u32 k = 0; k < a.homesN && !has; k++) {
        if (a.home(k).id.v != NONE || !(a.home(k).cls == b.home(i).cls)) continue;
        u32 l = k + 1;
        while (l < a.homesN && a.home(l).id.v != NONE) l++;
        has = l - k == j - i;
        for (u32 q = 0; has && q < j - i; q++)
          has = a.home(k + q).id == b.home(i + q).id && a.home(k + q).access == b.home(i + q).access;
      }
      if (!has)
        for (u32 q = i; q < j; q++) homePool.push(b.home(q));
      i = j;
    }
    a.hpool = &homePool;
    a.homesFrom = from;
    a.homesN = homePool.n - from;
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
  Access declaredAccess(ClassId x, Str n, bool typeOnly = false) const {
    Member m;
    return readOwn(x, n, m, typeOnly) ? m.access : Access::Public;
  }

  // ---- Entering declarations ----
  EventId add(const Event& e) {
    EventId id = log.push(e);
    if (e.tag == EventKind::ClassDecl) classIdx.push(ClassIdx{e.cls, id, EventId{}, EventId{}});
    if (e.tag == EventKind::Define || e.tag == EventKind::Complete)
      for (u32 i = 0; i < classIdx.n; i++)
        if (classIdx[i].id == e.cls) {
          // the start of the latest definition; the first completion, since a class is complete at a
          // point once any of its completions precedes it (completeQ in Lookup.lean), also where a
          // second definition, ill-formed ([basic.def.odr]/2), follows
          if (e.tag == EventKind::Define) classIdx[i].def = id;
          else if (classIdx[i].done.v == NONE) classIdx[i].done = id;
        }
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
  // A using-declarator that is a member-declaration of class `c` with access `a` binds `n` in the scope
  // of `c` to the declarations `named`, at its locus ([basic.scope.pdecl]/4): one `memberUsing` event for
  // each ([namespace.udecl]/1). It declares no member ([class.mem.general]/4). Mirrors
  // State.declareMemberUsing.
  void declareMemberUsing(ClassId c, Access a, Str n, const Named* named, u32 k) {
    for (u32 i = 0; i < k; i++) add(Event::mkMemberUsing(c, a, n, named[i].kind, named[i].id));
  }
  // Whether class `b` is a base class of class `d` ([class.derived.general]/2), by the log's `define`
  // events (isBaseOf in Parser.lean).
  bool isBaseOf(ClassId d, ClassId b) const;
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
  // found in the scope or the class where it was found, of the kind found ([basic.lookup.general]/4),
  // latest first.
  void lookupSet(const Found& f, Str n, Vec<u32>& out) const {
    if (f.pool) {
      for (u32 i = 0; i < f.poolN; i++) out.push((*f.pool)[f.poolFrom + i]);
      return;
    }
    if (f.kind == Found::None || f.id.v == NONE) return;
    if (f.injected) { out.push(f.id.v); return; }
    bool type = f.kind == Found::Type;
    for (u32 i = f.id.v + 1; i > 0; i--) {
      const Event& e = log.v[i - 1];
      bool match = f.in != NONE ? e.tag == EventKind::Decl && e.scope.v == f.in && e.name == n
                                : e.tag == EventKind::Member && e.cls == f.decl && e.name == n;
      bool kind = f.set == 1 ? e.kind.k == Kind::NonType
                  : f.set == 2 ? e.kind.isNamespace()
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
  // The scope of the enumeration `e`, which qualified lookup in it searches
  // ([basic.lookup.qual.general]/3): the enumeration scope its enum-specifier opens
  // ([basic.scope.enum]/1), the first after the declaration of the enumeration's name, which the
  // enum-specifier commits before it ([basic.scope.pdecl]/3); NONE for an unnamed enumeration, which
  // no nested-name-specifier names (enumScopeOf). It reads the log as regionOf does.
  ScopeId enumScopeOf(EnumId e) const {
    u32 i = 0;
    for (; i < log.size(); i++) {
      const Event& ev = log.v[i];
      if ((ev.tag == EventKind::Decl || ev.tag == EventKind::Member) && ev.kind.k == Kind::Type && !ev.kind.typedef_ &&
          (*types)[ev.kind.ty].kind == TyKind::Enum && (*types)[ev.kind.ty].enm == e)
        break;
    }
    for (i++; i < log.size(); i++)
      if (log.v[i].tag == EventKind::Scope && log.v[i].region.r == Region::Enum) return ScopeId{i};
    return ScopeId{};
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
  // The scopes of the namespaces enclosing the namespace whose scope is `s`, innermost first, the
  // global scope last: the `encl` of a using-directive that nominates it (enclosingNs), in the log's
  // pool.
  Span enclosingNs(ScopeId s) {
    Vec<Scope> ss;
    nsScopes(s, ss);
    Span sp{log.poolScopeId.n, 0};
    for (u32 i = 1; i < ss.n; i++) {
      log.poolScopeId.push(ss[i].id);
      sp.n++;
    }
    free(ss.p);
    return sp;
  }
  // A using-directive inhabiting the innermost scope that nominates the namespace `ns` whose scope
  // is `s` ([namespace.udir]/1); `isInline` for the one implicitly inserted for an inline namespace
  // ([namespace.def.general]/6) (usingDirective).
  void usingDirective(NsId ns, ScopeId s, bool isInline = false) {
    ScopeId here = innermost().id;
    Span encl = enclosingNs(s);
    add(Event::mkUsingDirective(here, ns, s, encl, isInline));
  }
  // Introduces `n` as a namespace-name into the innermost scope, a namespace scope, and enters the
  // namespace's scope ([namespace.def.general]/2): the namespace of key `named(scope, n)`, the
  // declaration binding `n` to it, then its scope, which the next event opens; an inline namespace
  // (/4), then the using-directive implicitly inserted into the enclosing namespace (/6), which
  // records that it is inline.
  NsId introduceNamespace(Str n, bool isInline = false) {
    ScopeId here = innermost().id;
    NsId ns = namespaces.declare(NsKey::mkNamed(here, n));
    add(Event::mkDecl(here, n, Kind::nspace(ns, ScopeId{next() + 1})));
    ScopeRegion sr{Region::NamedNs, ClassId{}, ns};
    EventId id = add(Event::mkScope(sr, false));
    if (isInline) add(Event::mkUsingDirective(here, ns, ScopeId{id.v}, enclosingNs(ScopeId{id.v}), true));
    scopes.push(Scope{ScopeId{id.v}, Region::NamedNs, ClassId{}, false, ns});
    return ns;
  }
  // Introduces the unnamed namespace of the innermost scope, a namespace scope, and enters its scope
  // ([namespace.unnamed]/1): the namespace of key `unnamed(scope)`, its scope, which the next event
  // opens, then the using-directive that nominates it in the enclosing namespace, `isInline` if the
  // definition is inline. No name is bound: the unique identifier is not a name of the program
  // (introduceUnnamed).
  NsId introduceUnnamed(bool isInline) {
    ScopeId here = innermost().id;
    NsId ns = namespaces.declare(NsKey::mkUnnamed(here));
    ScopeRegion sr{Region::NamedNs, ClassId{}, ns};
    EventId id = add(Event::mkScope(sr, false));
    add(Event::mkUsingDirective(here, ns, ScopeId{id.v}, enclosingNs(ScopeId{id.v}), isInline));
    scopes.push(Scope{ScopeId{id.v}, Region::NamedNs, ClassId{}, false, ns});
    return ns;
  }
  // The directive the definition that introduced the namespace `ns` inserted in its enclosing
  // namespace whose scope is `p`, if it inserted one: the namespace's scope and whether it is inline
  // ([namespace.def.general]/4, /6), by the events that answer `.directives p` (insertedDirective).
  bool insertedDirective(ScopeId p, NsId ns, ScopeId& sc, bool& isInline) const {
    for (u32 i = log.size(); i > 0; i--) {
      const Event& e = log.v[i - 1];
      if (e.tag == EventKind::UsingDirective && e.scope == p && e.ns == ns) {
        sc = e.nsScope;
        isInline = e.isInline;
        return true;
      }
    }
    return false;
  }
  // Whether the namespace `ns` is inline: its first definition was ([namespace.def.general]/4), as
  // the directive it inserted into its enclosing namespace records (isInlineNs).
  bool isInlineNs(NsId ns) const {
    if (ns.v >= namespaces.size()) return false;
    ScopeId sc;
    bool inl = false;
    return insertedDirective(namespaces[ns].scope, ns, sc, inl) && inl;
  }
  // S62: whether the scope `sc` is the scope of the namespace std of the global namespace ([namespace.std]), by the key
  // of its namespace (no read; State.isStdScope).
  bool isStdScope(const Scope& sc) const {
    return sc.region == Region::NamedNs && sc.ns.v < namespaces.size() &&
           namespaces[sc.ns] == NsKey::mkNamed(ScopeId{0}, Str("std"));
  }
  // S62: whether the namespace std of the global namespace has been declared, by its key (no read; State.stdDeclared).
  bool stdDeclared() const { return namespaces.find(NsKey::mkNamed(ScopeId{0}, Str("std"))).v != 0xffffffffu; }
  // Whether the namespace whose scope is `s` has internal linkage ([basic.link]/4): it is an unnamed
  // namespace or declared, directly or indirectly, within one (internalNs).
  bool internalNs(ScopeId s) const {
    Vec<Scope> ss;
    nsScopes(s, ss);
    bool r = false;
    for (u32 i = 0; i < ss.n && !r; i++)
      r = ss[i].region == Region::NamedNs && ss[i].ns.v < namespaces.size() && namespaces[ss[i].ns].tag == NsKeyKind::Unnamed;
    free(ss.p);
    return r;
  }
  // The scope a declaration's event binds its name in; NONE if it is not a declaration (declScope).
  ScopeId declScope(EventId e) const {
    if (e.v == NONE || e.v >= log.size() || log.v[e.v].tag != EventKind::Decl) return ScopeId{};
    return log.v[e.v].scope;
  }
  // [I] The target scope of a qualified declarator-id or class-head-name that nominates the
  // namespace scope `sc`, for the scope chain: that of the first nominable declaration `f` found
  // (the head of nsScopes of its scope), else `sc` itself.
  Scope targetScope(const Found& f, const Scope& sc) const {
    ScopeId t = declScope(f.id);
    if (t.v == NONE) return sc;
    Vec<Scope> ss;
    nsScopes(t, ss);
    Scope r = ss.n > 0 ? ss[0] : sc;
    free(ss.p);
    return r;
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
      // with `typeOnly` only types are considered, before the discarding of [basic.lookup.general]/4
      if (readOwnSet(x, n, m, f, typeOnly)) {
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
    auto same = [&](const Found& a, const Found& b) { return sameDeclsOf(a, b, n); };
    auto unite = [&](Found& a, const Found& b) { uniteHomes(a, b); };
    LSet set = lookupSetOf(View(*this), c, find, same, unite);
    bool r = set.result(c, out);
    set.release();
    return r;
  }
  // A search in the scope `si` ([basic.lookup.general]/3).
  // A class scope has no namespaces among its members, so Want::Nested considers its types.
  bool searchScope(u32 si, Str n, Want w, Found& out) const {
    const Scope& s = scopes[si];
    if (declOf(s.id, n, w, true, out)) return true;
    // a class has no namespaces among its members: a search that considers only namespaces
    // ([basic.lookup.udir]/1) finds nothing there
    if ((s.region == Region::Class || s.region == Region::Complete) && w != Want::Ns)
      return searchClass(s.cls, n, w != Want::All, out);
    return false;
  }
  // A declaration of `n` in the scope `si` alone, its class's own members for a class scope, which a
  // new declaration of `n` there would correspond to: the using-declarators that bind `n` there
  // correspond to none ([basic.scope.scope]/4), so they are left out; and, appended to `via` if
  // given, the declarations they name, which [namespace.udecl]/10 checks the new declaration against
  // (inScope).
  bool inScope(u32 si, Str n, Found& out, Vec<Named>* via = nullptr) const {
    const Scope& s = scopes[si];
    if (declOf(s.id, n, Want::All, false, out, via)) return true;
    if (s.region == Region::Class || s.region == Region::Complete) {
      // the class's own members; its member using-declarators correspond to none, the declarations
      // they name reported in `via` ([namespace.udecl]/8, /10). The member found is the latest after
      // [basic.lookup.general]/4, the latest that is not a type if there is one; all of them are
      // `named`, a class or an enumeration a data member, a member function or an enumerator hides
      // among them, which a declaration of the class or enumeration redeclares ([basic.scope.scope]/4)
      note(Read::mkMember(s.cls, n));
      u32 from = namedPool.n;
      u32 at = NONE;
      for (u32 i = end(); i > 0; i--) {
        const Event& e = log.v[i - 1];
        if (!(e.cls == s.cls) || !(e.name == n)) continue;
        if (e.tag == EventKind::MemberUsing) {
          if (via) via->push(Named{e.target, e.kind});
        } else if (e.tag == EventKind::Member) {
          if (at == NONE || (namedPool[at].kind.isType() && !e.kind.isType())) at = namedPool.n;
          namedPool.push(Named{EventId{i - 1}, e.kind});
        }
      }
      if (at == NONE) return false;
      out = Found::of(namedPool[at].kind, namedPool[at].id);
      out.decl = s.cls;
      out.naming = s.cls;
      out.hpool = &homePool;
      out.homesFrom = homePool.n;
      homePool.push(HomeRec{s.cls, EventId{}, Access::Public});
      out.homesN = 1;
      out.npool = &namedPool;
      out.namedFrom = from;
      out.namedN = namedPool.n - from;
      return true;
    }
    return false;
  }

  // ---- using-directives and inline namespaces ([basic.lookup.unqual]/1, /2, [namespace.qual]/1) ----
  // A using-directive is an event of its own at its point (UsingDirective), the one implicitly
  // inserted for an unnamed or an inline namespace included, and the read `.directives s` answers
  // those that inhabit scope `s`; so which directives are active, and the inline namespace set of a
  // namespace, are read from the log like its declarations (MODEL.md 5). A nominated namespace is
  // held as its directive's event: its scope `nsScope` and the scopes `encl` that contain it.

  // Whether scope `s` contains the namespace the directive `d` nominates ([basic.lookup.unqual]/2:
  // "each namespace contained by S"): it is its scope or that of a namespace enclosing it
  // (Nominated.containedBy).
  bool containedBy(u32 d, ScopeId s) const {
    const Event& e = log.v[d];
    if (e.nsScope == s) return true;
    for (u32 i = 0; i < e.encl.n; i++)
      if (log.poolScopeId[e.encl.from + i] == s) return true;
    return false;
  }
  static bool hasScope(const Vec<ScopeId>& v, ScopeId s, u32 from = 0) {
    for (u32 i = from; i < v.n; i++)
      if (v[i] == s) return true;
    return false;
  }
  // [basic.lookup.unqual]/1: the namespaces nominated by the using-directives active in scope
  // `start`, appended to those already found, `acc`, whose directives have been read: the directives
  // that inhabit it and, transitively, those that inhabit the scope of a namespace one of them
  // nominates. Each scope's directives are read once; a cycle of directives ends (activeFrom).
  void activeFrom(ScopeId start, Vec<u32>& acc) const {
    Vec<ScopeId> todo;
    todo.push(start);
    u32 head = 0;
    for (u32 fuel = 1000; fuel > 0 && head < todo.n; fuel--) {
      ScopeId x = todo[head++];
      Vec<u32> ds;
      readDirectives(x, ds);
      u32 from = acc.n;
      for (u32 i = 0; i < ds.n; i++) {
        bool seen = false;
        for (u32 k = 0; k < acc.n && !seen; k++) seen = log.v[acc[k]].nsScope == log.v[ds[i]].nsScope;
        if (!seen) acc.push(ds[i]);
      }
      for (u32 k = from; k < acc.n; k++) todo.push(log.v[acc[k]].nsScope);
      free(ds.p);
    }
    free(todo.p);
  }
  // Whether a scope of the chain can be inhabited by a using-directive ([namespace.udir]/2: a
  // namespace or a block scope); the others' directives are not read (Scope.directed).
  static bool directed(const Scope& s) {
    return s.region == Region::Namespace || s.region == Region::NamedNs || s.region == Region::Block;
  }
  // The results `fs` of several searches as one lookup's ([basic.lookup.unqual]/2,
  // [namespace.qual]/1), the first that of the scope itself (unite): nothing if none finds anything;
  // one search's result alone; otherwise their declarations together, each once, the first kept,
  // without discarding a class or an enumeration because of a declaration another search found
  // ([namespace.qual]/4, note), if they all denote one entity or are all of declarations neither of
  // a type nor of a namespace (functions among them, which semantic analysis tells:
  // [basic.lookup.general]/1); else an ambiguous result (`nsAmbiguous`).
  bool unite(const Vec<Found>& fs, Str n, Found& out) const {
    if (fs.n == 0) return false;
    if (fs.n == 1) {
      out = fs[0];
      return true;
    }
    bool allNonType = true, same = true;
    for (u32 i = 0; i < fs.n; i++) allNonType = allNonType && fs[i].kind == Found::NonType;
    for (u32 i = 1; i < fs.n; i++) same = same && fs[i].sameEntity(fs[0]);
    if (!allNonType && !same) {
      out = Found{};
      out.kind = Found::NonType;
      out.ambiguous = true;
      out.nsAmbiguous = true;
      return true;
    }
    Vec<u32> all;
    for (u32 i = 0; i < fs.n; i++) lookupSet(fs[i], n, all);
    out = fs[0];
    out.pool = &unitedPool;
    out.poolFrom = unitedPool.n;
    for (u32 i = 0; i < all.n; i++) {
      bool seen = false;
      for (u32 k = out.poolFrom; k < unitedPool.n && !seen; k++) seen = unitedPool[k] == all[i];
      if (!seen) unitedPool.push(all[i]);
    }
    out.poolN = unitedPool.n - out.poolFrom;
    out.id = out.poolN > 0 ? EventId{unitedPool[out.poolFrom]} : EventId{};
    free(all.p);
    // the declarations found, with their kinds, each once
    Vec<Named> named;
    for (u32 i = 0; i < fs.n; i++)
      for (u32 k = 0; k < fs[i].namedN; k++) {
        const Named& x = fs[i].named(k);
        bool seen = false;
        for (u32 j = 0; j < named.n && !seen; j++) seen = named[j].id == x.id;
        if (!seen) named.push(x);
      }
    out.npool = &namedPool;
    out.namedFrom = namedPool.n;
    for (u32 i = 0; i < named.n; i++) namedPool.push(named[i]);
    out.namedN = named.n;
    free(named.p);
    return true;
  }
  // The search of the scope of a namespace ([basic.lookup.general]/3): what declOf finds there, its
  // using-declarators replaced unless `replace` is false (Nominable) (searchNs).
  bool searchNs(ScopeId x, Str n, Want w, Found& out, bool replace = true) const { return declOf(x, n, w, replace, out); }
  // Unqualified name lookup ([basic.lookup.unqual]/1 to /3; unqualQ): for each scope S of the chain,
  // from the innermost, the unqualified search of S: the search of S and those of the namespaces
  // contained by S that are nominated by a using-directive active in a scope between the point and S
  // (`pending`, the directives of the scopes already passed with those of S), each searched once
  // (`searched`; S itself is searched as S), united; the parent scope's if it finds nothing.
  Found unqualQ(Str n, Want w) const {
    Vec<u32> pending;
    Vec<ScopeId> searched;
    Vec<Found> fs;
    Vec<ScopeId> nss;
    Found r;
    bool got = false;
    for (u32 i = scopes.n; i > 0 && !got; i--) {
      const Scope& s = scopes[i - 1];
      if (directed(s)) activeFrom(s.id, pending);
      fs.n = 0;
      nss.n = 0;
      Found here;
      if (searchScope(i - 1, n, w, here)) fs.push(here);
      for (u32 k = 0; k < pending.n; k++) {
        ScopeId x = log.v[pending[k]].nsScope;
        if (containedBy(pending[k], s.id) && x != s.id && !hasScope(searched, x)) nss.push(x);
      }
      for (u32 k = 0; k < nss.n; k++) {
        Found g;
        if (searchNs(nss[k], n, w, g)) fs.push(g);
      }
      got = unite(fs, n, r);
      for (u32 k = 0; k < nss.n; k++) searched.push(nss[k]);
    }
    free(pending.p);
    free(searched.p);
    free(fs.p);
    free(nss.p);
    return got ? r : Found{};
  }
  // The inline namespace set of the namespace whose scope is `s` ([namespace.def.general]/7),
  // appended to `acc`, the namespace's own scope first: the transitive closure of its inline
  // namespaces, by the directives of inline namespaces that inhabit its scope and theirs (/6)
  // (inlineSet).
  void inlineSet(ScopeId s, Vec<ScopeId>& acc) const {
    u32 base = acc.n;
    acc.push(s);
    Vec<ScopeId> todo;
    todo.push(s);
    u32 head = 0;
    for (u32 fuel = 1000; fuel > 0 && head < todo.n; fuel--) {
      ScopeId x = todo[head++];
      Vec<u32> ds;
      readDirectives(x, ds);
      u32 from = acc.n;
      for (u32 i = 0; i < ds.n; i++)
        if (log.v[ds[i]].isInline && !hasScope(acc, log.v[ds[i]].nsScope, base)) acc.push(log.v[ds[i]].nsScope);
      for (u32 k = from; k < acc.n; k++) todo.push(acc[k]);
      free(ds.p);
    }
    free(todo.p);
  }
  // A search made by a qualified lookup in a namespace, remembered (QualState.done).
  struct Searched { ScopeId s; bool has; Found f; };
  // The searches of the scopes `xs`, each made once: a scope already searched (`done`) gives its
  // earlier result; what they found appended to `out` (searchAll).
  void searchAll(Str n, Want w, bool replace, const Vec<ScopeId>& xs, Vec<Searched>& done, Vec<Found>& out) const {
    for (u32 i = 0; i < xs.n; i++) {
      u32 k = 0;
      while (k < done.n && done[k].s != xs[i]) k++;
      if (k == done.n) {
        Searched d{xs[i], false, Found{}};
        d.has = searchNs(xs[i], n, w, d.f, replace);
        done.push(d);
      }
      if (done[k].has) out.push(done[k].f);
    }
  }
  // [namespace.qual]/1: qualified name lookup in the namespace whose scope is `s` (qualNs): the
  // searches of `s` and of every element of its inline namespace set; if they find nothing, the
  // qualified lookups in each namespace nominated by a using-directive that inhabits `s` or an
  // element of its inline namespace set, except those already made (`roots`), so each namespace is
  // a root once and a cycle of directives ends (/3); the results of all those found, appended to
  // `out`. Each scope is searched at most once (`done`).
  void qualNs(Str n, Want w, u32 fuel, ScopeId s, Vec<ScopeId>& roots, Vec<Searched>& done, Vec<Found>& out) const {
    if (fuel == 0) return;
    Vec<ScopeId> set;
    inlineSet(s, set);
    roots.push(s);
    u32 from = out.n;
    searchAll(n, w, true, set, done, out);
    if (out.n > from) {
      free(set.p);
      return;
    }
    Vec<ScopeId> noms;
    for (u32 i = 0; i < set.n; i++) {
      Vec<u32> ds;
      readDirectives(set[i], ds);
      for (u32 k = 0; k < ds.n; k++) noms.push(log.v[ds[k]].nsScope);
      free(ds.p);
    }
    free(set.p);
    for (u32 i = 0; i < noms.n; i++)
      if (!hasScope(roots, noms[i])) qualNs(n, w, fuel - 1, noms[i], roots, done, out);
    free(noms.p);
  }

  // The classification query (classifyQ in Lookup.lean).
  Found classifyFresh(Lookup l, Str n, ClassId c, ScopeId sc) const {
    Found f;
    switch (l) {
      case Lookup::Unqual: return unqualQ(n, Want::All);
      case Lookup::TypeOnly: return unqualQ(n, Want::Types);
      case Lookup::Nested: return unqualQ(n, Want::Nested);
      case Lookup::NsName: return unqualQ(n, Want::Ns);
      case Lookup::InNs:
      case Lookup::InNsNested:
      case Lookup::InNsTypes:
      case Lookup::InNsNs: {
        Want w = l == Lookup::InNs          ? Want::All
                 : l == Lookup::InNsNested  ? Want::Nested
                 : l == Lookup::InNsTypes   ? Want::Types
                                            : Want::Ns;
        Vec<ScopeId> roots;
        Vec<Searched> done;
        Vec<Found> fs;
        qualNs(n, w, 1000, sc, roots, done, fs);
        if (!unite(fs, n, f)) f = Found{};
        free(roots.p);
        free(done.p);
        free(fs.p);
        return f;
      }
      case Lookup::Nominable: {
        Vec<ScopeId> set;
        inlineSet(sc, set);
        Vec<Searched> done;
        Vec<Found> fs;
        searchAll(n, Want::All, false, set, done, fs);
        if (!unite(fs, n, f)) f = Found{};
        free(set.p);
        free(done.p);
        free(fs.p);
        return f;
      }
      case Lookup::FnsIn:
        // a search: a using-declarator replaced by the declarations it names ([basic.lookup.general]/3)
        if (!readFns(sc, n, f)) return Found{};
        return f;
      case Lookup::InScope:
        if (!searchNs(sc, n, Want::All, f)) return Found{};
        return f;
      case Lookup::Enumerators: {
        // the declarations of the enumeration's scope: its enumerators ([basic.scope.enum]/1), in the
        // order of the enumerator-list
        note(Read::mkDeclsIn(sc));
        f.npool = &namedPool;
        f.namedFrom = namedPool.n;
        for (u32 i = 0; i < end(); i++)
          if (log.v[i].tag == EventKind::Decl && log.v[i].scope == sc) namedPool.push(Named{EventId{i}, log.v[i].kind});
        f.namedN = namedPool.n - f.namedFrom;
        return f;
      }
      case Lookup::Innermost: {
        if (scopes.n == 0) return Found{};
        Vec<Named> via;
        if (!inScope(scopes.n - 1, n, f, &via)) {
          f = Found{};
          // [basic.scope.block]/2: and the parent scope of a guarded one
          if (scopes[scopes.n - 1].guard && scopes.n > 1 && inScope(scopes.n - 2, n, f)) f.parent = true;
          else f = Found{};
        }
        if (via.n > 0) {
          f.npool = &namedPool;
          f.viaFrom = namedPool.n;
          for (u32 i = 0; i < via.n; i++) namedPool.push(via[i]);
          f.viaN = via.n;
        }
        free(via.p);
        return f;
      }
      case Lookup::Member:
      case Lookup::MemberTypes: {
        bool typeOnly = l == Lookup::MemberTypes;
        auto find = [&](ClassId x, Found& g) {
          Member m;
          if (readOwnSet(x, n, m, g, typeOnly)) {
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
        auto same = [&](const Found& a, const Found& b) { return sameDeclsOf(a, b, n); };
        auto unite = [&](Found& a, const Found& b) { uniteHomes(a, b); };
        LSet set = lookupSetOf(View(*this), c, find, same, unite);
        set.result(c, f);
        set.release();
        return f;
      }
      case Lookup::Own: {
        Member m;
        if (readOwnSet(c, n, m, f)) {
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
  // In each class where the lookup set was found: the access of the using-declarator that names the
  // declaration there, else of its member-declaration ([class.access.general]/4; memberAccessibleQ).
  // With `typeOnly`, the member type a type-only lookup finds ([basic.lookup.general]/4).
  bool memberAccessible(ClassId c, Str n, bool typeOnly = false) const { return memberAccessibleIn(View(*this), c, n, typeOnly); }
  // S61 (memberTypeAccessibleAt in Lookup.lean): memberAccessible at point `p` of the log in the access context `acc`, for
  // semantic analysis.
  struct AtView : View {
    const ClassId* acc;
    u32 accN;
    AtView(const State& st, const ClassId* a, u32 n) : View(st), acc(a), accN(n) {}
    bool any() const override { return false; }
    u32 inMemberN() const override { return accN; }
    ClassId inMember(u32 k) const override { return acc[k]; }
    bool isIn(ClassId c) const override {
      for (u32 i = 0; i < accN; i++)
        if (acc[i] == c) return true;
      return false;
    }
  };
  bool memberAccessibleAt(u32 p, const ClassId* acc, u32 accN, ClassId c, Str n, bool typeOnly) const {
    u32 saved = limit;
    limit = p;
    bool r = memberAccessibleIn(AtView(*this, acc, accN), c, n, typeOnly);
    limit = saved;
    return r;
  }
  bool memberAccessibleIn(const AccessView& v, ClassId c, Str n, bool typeOnly) const {
    Found f = classifyFresh(typeOnly ? Lookup::MemberTypes : Lookup::Member, n, c, ScopeId{});
    if (f.decl.v == NONE) return true;
    if (f.homesN == 0)
      return v.memberAccessible(f.decl, f.injected ? Access::Public : declaredAccess(f.decl, n, typeOnly), c);
    for (u32 i = 0; i < f.homesN; i++) {
      if (f.home(i).id.v != NONE) continue;
      ClassId y = f.home(i).cls;
      Access acc = Access::Public;
      bool viaUsing = false;
      for (u32 j = i + 1; j < f.homesN && f.home(j).id.v != NONE; j++)
        if (f.home(j).id == f.id) { acc = f.home(j).access; viaUsing = true; }
      if (!viaUsing) acc = f.injected ? Access::Public : declaredAccess(y, n, typeOnly);
      if (v.memberAccessible(y, acc, c)) return true;
    }
    return false;
  }

  // The declarations of the lookup set of `n` in class `c`, designated in `c`, that cannot be named here,
  // each judged as memberAccessible judges the set's first: in each class where the set was found, with
  // the access of the using-declarator of that class that names it, else of its own member-declaration
  // ([class.access.general]/4); [namespace.udecl]/14 asks it of the declarations a member
  // using-declarator names, which semantic analysis decides (inaccessibleQ in Lookup.lean).
  void inaccessible(ClassId c, Str n, Vec<u32>& out) const {
    Found f = classifyFresh(Lookup::Member, n, c, ScopeId{});
    if (f.decl.v == NONE) return;
    Vec<u32> set;
    lookupSet(f, n, set);
    auto own = [&](ClassId y, u32 i) {
      if (f.injected) return Access::Public;
      const Event& e = log.v[i];
      return e.tag == EventKind::Member && e.cls == y ? e.access : Access::Public;
    };
    for (u32 k = 0; k < set.n; k++) {
      u32 i = set[k];
      bool ok = false;
      if (f.homesN == 0) ok = View(*this).memberAccessible(f.decl, own(f.decl, i), c);
      for (u32 h = 0; h < f.homesN && !ok; h++) {
        if (f.home(h).id.v != NONE) continue;
        ClassId y = f.home(h).cls;
        Access acc = own(y, i);
        for (u32 j = h + 1; j < f.homesN && f.home(j).id.v != NONE; j++)
          if (!f.injected && f.home(j).id.v == i) acc = f.home(j).access;
        ok = View(*this).memberAccessible(y, acc, c);
      }
      if (!ok) out.push(i);
    }
    free(set.p);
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

inline bool State::isBaseOf(ClassId d, ClassId b) const { return View(*this).derived(d, b); }

}  // namespace lookup
}  // namespace lang
