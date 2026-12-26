#pragma once
#include "lang.h"

// Argument-dependent name lookup ([basic.lookup.argdep]): the associated entities of the types of a
// call's arguments (/3) and their associated namespaces (/4), as one pure function of the types and
// of what the tables of the program say of classes and enumerations. The search of each associated
// namespace for the name is the classification query (lookup::Lookup::FnsIn), so its reads are
// recorded; semantic analysis adds the functions it finds to the candidates overload resolution
// ranks (sema.cpp, MODEL.md 14). The subset has no templates, friends, inline namespaces or modules,
// so the template arguments of /3, the friends and the module rule of /4 and the inline namespace
// sets do not arise. Mirrors formal/Cxx/Sema/Adl.lean; the results are lists in the reference's
// order.
namespace lang {
namespace adl {

using lookup::ClassId;
using lookup::EnumId;
using lookup::ScopeId;

// What the program's tables say of its classes and enumerations, as far as /3 and /4 ask: the class
// a class or an enumeration is a member of ([class.nest], [class.mem.general]/3), a complete
// class's direct base classes ([class.derived.general]/2), and the scope of the innermost enclosing
// namespace of each, the global scope for the global namespace ([basic.scope.namespace]/1).
struct Tables {
  virtual ClassId outer(ClassId c) const = 0;
  virtual ClassId enumOuter(EnumId e) const = 0;
  // The direct base classes of a complete class; none for an incomplete one.
  virtual u32 baseCount(ClassId c) const = 0;
  virtual ClassId base(ClassId c, u32 i) const = 0;
  virtual ScopeId classNs(ClassId c) const = 0;
  virtual ScopeId enumNs(EnumId e) const = 0;
  virtual ~Tables() {}
};

// An associated entity ([basic.lookup.argdep]/3): a class or an enumeration.
struct Entity {
  bool isEnum;
  ClassId cls;
  EnumId enm;
};

inline bool contains(const Vec<ClassId>& v, ClassId c) {
  for (u32 i = 0; i < v.n; i++)
    if (v[i] == c) return true;
  return false;
}

// The direct and indirect base classes of the class `c`, each once, appended to `acc`
// ([basic.lookup.argdep]/3; basesOf, from the work list [c]).
inline void basesOf(const Tables& tb, ClassId c, Vec<ClassId>& acc) {
  Vec<ClassId> work;   // the work list, its head last
  work.push(c);
  u32 from = acc.n;
  for (u32 fuel = 1000; fuel > 0 && work.n > 0; fuel--) {
    ClassId x = work[--work.n];
    Vec<ClassId> fresh;
    u32 nb = tb.baseCount(x);
    for (u32 i = 0; i < nb; i++) {
      ClassId b = tb.base(x, i);
      bool seen = contains(fresh, b);
      for (u32 k = from; k < acc.n && !seen; k++) seen = acc[k] == b;
      if (!seen) fresh.push(b);
    }
    // `new ++ cs`: the new ones before the rest, the first of them next
    for (u32 i = fresh.n; i > 0; i--) work.push(fresh[i - 1]);
    for (u32 i = 0; i < fresh.n; i++) acc.push(fresh[i]);
    free(fresh.p);
  }
  free(work.p);
}

// The associated entities of class `c`: the class itself, the class of which it is a member, if
// any, and its direct and indirect base classes.
inline void classEntities(const Tables& tb, ClassId c, Vec<Entity>& out) {
  out.push(Entity{false, c, EnumId{}});
  ClassId o = tb.outer(c);
  if (o.v != NONE) out.push(Entity{false, o, EnumId{}});
  Vec<ClassId> bs;
  basesOf(tb, c, bs);
  for (u32 i = 0; i < bs.n; i++) out.push(Entity{false, bs[i], EnumId{}});
  free(bs.p);
}

// [basic.lookup.argdep]/3: the associated entities of an argument of type `t`, appended to `out`. A
// fundamental type has none; a class (a union included) the class itself, the class of which it is
// a member, if any, and, if it is complete, its direct and indirect base classes; an enumeration the
// enumeration and, if it is a class member, the member's class; a pointer to `U` or an array of `U`
// those of `U`; a pointer to a data member of class `X` those of the member type and of `X`. A
// reference is not the type of an argument, which is an expression ([expr.type]/1); its referred
// type's are taken as those of the argument. (The subset forms no function types with parameters.)
inline void entities(const Tables& tb, const Types& types, TypeId t, Vec<Entity>& out, u32 fuel = 1000) {
  if (fuel == 0) return;
  const Type& x = types[t];
  switch (x.kind) {
    case TyKind::Basic: return;
    case TyKind::Class: classEntities(tb, x.cls, out); return;
    case TyKind::Enum: {
      out.push(Entity{true, ClassId{}, x.enm});
      ClassId o = tb.enumOuter(x.enm);
      if (o.v != NONE) out.push(Entity{false, o, EnumId{}});
      return;
    }
    case TyKind::Ptr:
    case TyKind::Array:
    case TyKind::Ref: entities(tb, types, x.inner, out, fuel - 1); return;
    case TyKind::Func: return;
    case TyKind::MemPtr:
      entities(tb, types, x.inner, out, fuel - 1);
      classEntities(tb, x.cls, out);
      return;
  }
}

// The innermost enclosing namespace of an associated entity, by its scope.
inline ScopeId nsOf(const Tables& tb, const Entity& e) { return e.isEnum ? tb.enumNs(e.enm) : tb.classNs(e.cls); }

// [basic.lookup.argdep]/4: the associated namespaces of a call, by their scopes, appended to `out`:
// the innermost enclosing namespaces of the associated entities of its arguments' types, each once,
// the first occurrence kept (dedup; the inline namespace sets of the subset are empty).
inline void namespaces(const Tables& tb, const Types& types, const TypeId* args, u32 n, Vec<ScopeId>& out) {
  Vec<Entity> es;
  for (u32 i = 0; i < n; i++) entities(tb, types, args[i], es);
  for (u32 i = 0; i < es.n; i++) {
    ScopeId s = nsOf(tb, es[i]);
    bool seen = false;
    for (u32 k = 0; k < out.n && !seen; k++) seen = out[k] == s;
    if (!seen) out.push(s);
  }
  free(es.p);
}

// The declarations argument-dependent lookup finds (`found`): those that the search of each
// associated namespace finds (`search(scope, out)`, the classification query FnsIn at the point of
// the call), in the order of the namespaces ([basic.lookup.argdep]/4, first bullet).
template <class F>
void found(F& search, const Vec<ScopeId>& nss, Vec<u32>& out) {
  for (u32 i = 0; i < nss.n; i++) search(nss[i], out);
}

}  // namespace adl
}  // namespace lang
