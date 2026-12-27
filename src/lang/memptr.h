#pragma once
#include "lang.h"

// Pointers to data members (MODEL.md 9.1, 14): their values, the conversions between a base and a
// derived class ([conv.mem]/2, [expr.static.cast]/11) and equality ([expr.eq]/5). Mirrors
// formal/Cxx/Sema/MemPtr.lean; the machine and constant evaluation both apply these functions.
// Indirection ([expr.mptr.oper]/4, MemPtr.apply) is the machine's, which holds the objects.
namespace lang::memptr {

// A pointer to data member value that is not the null member pointer value (MemPtrV): the class
// `cls` of which the original member is a direct member, its path there (`member`: [k], or [k, j]
// for the member j of the anonymous union member k), and at most one of two parts relating `cls`
// to the class X of the value's type: `down`, the path of base-specifiers from X to its base class
// subobject of class `cls` (after implicit conversions, [conv.mem]/2), or `up`, the path from `cls`
// to its base class subobject of class X (after static_cast, [expr.static.cast]/11). In `steps`:
// `up`, then `down`, then `member`. No step is virtual.
struct MemPtrV {
  lookup::ClassId cls{};
  u32 steps[kMaxPath];
  u32 upN = 0, downN = 0, memberN = 0;
  const u32* up() const { return steps; }
  const u32* down() const { return steps + upN; }
  const u32* member() const { return steps + upN + downN; }
  u32 n() const { return upN + downN + memberN; }
};

// Builds a value from its parts; false if it would be longer than kMaxPath.
inline bool make(MemPtrV& v, lookup::ClassId cls, const u32* up, u32 upN, const u32* down, u32 downN, const u32* member,
                 u32 memberN) {
  if (upN + downN + memberN > kMaxPath) return false;
  MemPtrV r;
  r.cls = cls;
  for (u32 i = 0; i < upN; i++) r.steps[i] = up[i];
  for (u32 i = 0; i < downN; i++) r.steps[upN + i] = down[i];
  for (u32 i = 0; i < memberN; i++) r.steps[upN + downN + i] = member[i];
  r.upN = upN;
  r.downN = downN;
  r.memberN = memberN;
  v = r;
  return true;
}

inline bool sameSteps(const u32* a, u32 an, const u32* b, u32 bn) {
  if (an != bn) return false;
  for (u32 i = 0; i < an; i++)
    if (a[i] != b[i]) return false;
  return true;
}
// Whether `xs` ends with `s` (MemPtr.cutSuffix: then xs without it is its first xn - sn steps).
inline bool endsWith(const u32* xs, u32 xn, const u32* s, u32 sn) { return sn <= xn && sameSteps(xs + (xn - sn), sn, s, sn); }
// Whether `xs` starts with `s`.
inline bool startsWith(const u32* xs, u32 xn, const u32* s, u32 sn) { return sn <= xn && sameSteps(xs, sn, s, sn); }

// The class of the base class subobject at the path of base-specifiers `p` of an object of class `c`
// (Layouts.typeAt of `.classT c` for such a path); false if a step is not a class.
inline bool classAt(const Layouts& L, const Types& types, lookup::ClassId c, const u32* p, u32 n, lookup::ClassId& out) {
  for (u32 i = 0; i < n; i++) {
    const ClassLayout* cl = L.cls(c);
    if (!cl || p[i] >= cl->membersN) return false;
    TypeId t = L.member(*cl, p[i]);
    if (types[t].kind != TyKind::Class) return false;
    c = types[t].cls;
  }
  out = c;
  return true;
}

// The outcome of a conversion: the value, undefined behavior, or a value longer than kMaxPath.
enum class Conv : u8 { Ok, Undefined, TooDeep };

// [conv.mem]/2 (MemPtr.toDerived): `v`, of a pointer to member of class X, converted to one of the
// class `d` derived from it, `p` the path of base-specifiers from `d` to its base class subobject of
// class X. Undefined where the value has `up` and `d`'s X subobject at `p` is not the X subobject at
// `up` of an object of class `cls`, `d` being neither the base class subobject of `cls` at the rest of
// `up` nor `cls` the base class subobject of `d` at the rest of `p` (MODEL.md 14 [I]).
inline Conv toDerived(const Layouts& L, const Types& types, lookup::ClassId d, const u32* p, u32 pN, MemPtrV& v) {
  MemPtrV r;
  lookup::ClassId at;
  if (v.upN == 0) {
    if (pN + v.downN + v.memberN > kMaxPath) return Conv::TooDeep;
    // p, then down
    u32 down[kMaxPath];
    for (u32 i = 0; i < pN; i++) down[i] = p[i];
    for (u32 i = 0; i < v.downN; i++) down[pN + i] = v.down()[i];
    make(r, v.cls, nullptr, 0, down, pN + v.downN, v.member(), v.memberN);
  } else if (endsWith(v.up(), v.upN, p, pN)) {
    u32 qN = v.upN - pN;
    if (!classAt(L, types, v.cls, v.up(), qN, at) || at != d) return Conv::Undefined;
    make(r, v.cls, v.up(), qN, nullptr, 0, v.member(), v.memberN);
  } else if (endsWith(p, pN, v.up(), v.upN)) {
    u32 qN = pN - v.upN;
    if (!classAt(L, types, d, p, qN, at) || at != v.cls) return Conv::Undefined;
    make(r, v.cls, nullptr, 0, p, qN, v.member(), v.memberN);
  } else {
    return Conv::Undefined;
  }
  v = r;
  return Conv::Ok;
}

// [expr.static.cast]/11 (MemPtr.toBase): `v`, of a pointer to member of class X, converted to one of
// its base class at the path of base-specifiers `p` from X. Undefined where `down` and `p` diverge, the
// base class neither containing the member nor being a base class of its class, per subobject
// (MODEL.md 14 [I]).
inline Conv toBase(const u32* p, u32 pN, MemPtrV& v) {
  MemPtrV r;
  if (v.upN != 0 || v.downN == 0) {
    u32 up[kMaxPath];
    if (v.upN + pN + v.memberN > kMaxPath) return Conv::TooDeep;
    for (u32 i = 0; i < v.upN; i++) up[i] = v.up()[i];
    for (u32 i = 0; i < pN; i++) up[v.upN + i] = p[i];
    make(r, v.cls, up, v.upN + pN, nullptr, 0, v.member(), v.memberN);
  } else if (startsWith(v.down(), v.downN, p, pN)) {
    make(r, v.cls, nullptr, 0, v.down() + pN, v.downN - pN, v.member(), v.memberN);
  } else if (startsWith(p, pN, v.down(), v.downN)) {
    make(r, v.cls, p + v.downN, pN - v.downN, nullptr, 0, v.member(), v.memberN);
  } else {
    return Conv::Undefined;
  }
  v = r;
  return Conv::Ok;
}

// Whether class `b` is a base class of class `d`, by the layouts (Layouts.baseClasses).
// MemPtr.apply in MemPtr.lean: the path of the subobject that `v` selects from the object at `obj` (of `objN` steps)
// of an object of type `root`: `obj`, then `down` and `member`; with `up`, from the object of class `cls` of which
// `obj` is the base class subobject at `up`, none if it is not one. Constant evaluation applies it; the machine,
// which holds the objects, checks the same steps.
inline bool apply(const Layouts& L, const Types& types, TypeId root, const u32* obj, u32 objN, const MemPtrV& v, u32* out,
                  u32& outN) {
  u32 o = objN;
  if (v.upN != 0) {
    if (!endsWith(obj, objN, v.up(), v.upN)) return false;
    o = objN - v.upN;
    TypeId at = L.typeAt(types, root, obj, o);
    if (types[at].kind != TyKind::Class || types[at].cls != v.cls) return false;
  }
  if (o + v.downN + v.memberN > kMaxPath) return false;
  outN = 0;
  for (u32 i = 0; i < o; i++) out[outN++] = obj[i];
  for (u32 i = 0; i < v.downN; i++) out[outN++] = v.down()[i];
  for (u32 i = 0; i < v.memberN; i++) out[outN++] = v.member()[i];
  return true;
}

inline bool isBaseOf(const Layouts& L, const Types& types, lookup::ClassId b, lookup::ClassId d, u32 fuel = 1000) {
  if (fuel == 0) return false;
  const ClassLayout* c = L.cls(d);
  if (!c) return false;
  for (u32 k = 0; k < c->nbases; k++) {
    TypeId t = L.member(*c, k);
    if (types[t].kind != TyKind::Class) continue;
    if (types[t].cls == b || isBaseOf(L, types, b, types[t].cls, fuel - 1)) return true;
  }
  return false;
}
// Whether two classes are one class or one a base class of the other (MemPtr.related).
inline bool related(const Layouts& L, const Types& types, lookup::ClassId a, lookup::ClassId b) {
  return a == b || isBaseOf(L, types, b, a) || isBaseOf(L, types, a, b);
}

// [expr.eq]/5 (memPtrEq in MemPtr.lean): whether two values of one pointer to data member type
// compare equal, `a` or `b` null for the null member pointer value: 1 equal, 0 unequal, 2
// unspecified (members of two classes neither a base class of the other, each value referring to a
// member of `cls` if it has `up`, MODEL.md 14 [I]); otherwise equal if the parts are and the first `n`
// steps of `member` (0 for a union, 1 for another class, Env.memPtrDepth).
inline u32 eq(const Layouts& L, const Types& types, u32 n, const MemPtrV* a, const MemPtrV* b) {
  if (!a || !b) return !a && !b ? 1 : 0;
  if (a->upN != 0 && b->upN != 0 && a->cls != b->cls) return related(L, types, a->cls, b->cls) ? 0 : 2;
  if (!sameSteps(a->up(), a->upN, b->up(), b->upN) || !sameSteps(a->down(), a->downN, b->down(), b->downN)) return 0;
  u32 an = a->memberN < n ? a->memberN : n, bn = b->memberN < n ? b->memberN : n;
  return sameSteps(a->member(), an, b->member(), bn) ? 1 : 0;
}

}  // namespace lang::memptr
