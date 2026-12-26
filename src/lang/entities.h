#pragma once
#include "events.h"

// Entities with IDs (MODEL.md 3; DESIGN.md, "Entities"): so far the functions, the entries of one
// table indexed by FunId whose entries are the keys of the schema's Fun node. Semantic analysis
// decides a declaration's function from its key before it stores the ID anywhere: the entry whose
// key the declaration has, or else a new entry; entries are never changed or merged afterwards.
// Mirrors formal/Cxx/Sema/Entities.lean.
namespace lang {
namespace lookup {

// [basic.scope.scope]/3: corresponding object parameters of two implicit object member functions
// (objectCorresponds in Entities.lean).
inline bool objectCorresponds(bool c, bool c2, RefQual q, RefQual q2) { return c == c2 && (q == q2 || q < 0 || q2 < 0); }

// Two parameter-type-lists of the table, by type identity.
inline bool sameParams(const FunTable& t, Span a, Span b) {
  if (a.n != b.n) return false;
  for (u32 i = 0; i < a.n; i++)
    if (t.poolTy[a.from + i] != t.poolTy[b.from + i]) return false;
  return true;
}

// Whether a declaration with key `b` declares the function whose key is `a` ([basic.scope.scope]/4,
// [basic.link]/8, [dcl.link]/7; Fun.same in Entities.lean).
inline bool same(const FunTable& t, const Fun& a, const Fun& b) {
  if (a.tag != b.tag) return false;
  switch (a.tag) {
    // the same target scope, the namespace ([basic.link]/8), unless both have C language linkage
    // ([dcl.link]/7)
    case FunKind::Free:
      return a.name == b.name && ((sameParams(t, a.params, b.params) && a.ns == b.ns) || (a.cLinkage && b.cLinkage));
    case FunKind::Method:
      return a.cls == b.cls && a.name == b.name && sameParams(t, a.params, b.params) && a.move == b.move &&
             (a.isStatic || b.isStatic || objectCorresponds(a.isConst, b.isConst, a.refQual, b.refQual));
    case FunKind::Ctor: return a.cls == b.cls && sameParams(t, a.params, b.params);
    case FunKind::Dtor: return a.cls == b.cls;
  }
  return false;
}

// A parameter-type-list in the table's pool, for a key.
inline Span paramsOf(FunTable& t, const TypeId* ps, u32 n) {
  Span s{t.poolTy.n, n};
  for (u32 i = 0; i < n; i++) t.poolTy.push(ps[i]);
  return s;
}

// The function a declaration with key `k` declares: the first entry whose key it has
// ([basic.link]/8), or else a new entry at the end (Funs.declare).
inline FunId declare(FunTable& t, const Fun& k) {
  for (u32 i = 0; i < t.size(); i++)
    if (same(t, t.v[i], k)) return FunId{i};
  return t.push(k);
}

// [except.spec]/1, /4, /8: whether a function of the subset, which has no noexcept-specifier, has a
// non-throwing exception specification: a destructor does; every other function is potentially-throwing
// (Fun.nonThrowing in Entities.lean, with its [I] on the implicit ones of /7 and /9).
inline bool nonThrowing(const Fun& f) { return f.tag == FunKind::Dtor; }

// The table in its text form, one function a line after its ID (Funs.print).
inline void printFuns(FILE* out, const FunTable& t, const PrintCx& cx) {
  for (u32 i = 0; i < t.size(); i++) {
    fprintf(out, "fun %u ", i);
    print(out, t.v[i], t, cx);
    fputc('\n', out);
  }
}

}  // namespace lookup
}  // namespace lang
