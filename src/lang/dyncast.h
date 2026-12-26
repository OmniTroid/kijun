#pragma once
#include "access.h"

// The run-time check of dynamic_cast ([expr.dynamic.cast]/8, /9): a pure function of the data semantic
// analysis writes into the program for each polymorphic class (Program::dynClasses) and of what the
// record of the dynamic type gives the machine: the class of the most derived object and the canonical
// path of the subobject the operand points to in it. Mirrors formal/Cxx/Sema/DynCast.lean; the machine
// applies it (MODEL.md 14).
namespace lang::dyncast {

// A base class subobject of an object of a class (DynSub): its identity (Sub: the virtual base class
// it is or is in, and the path of non-virtual base-specifiers from there or from the object), its
// canonical path in a most derived object of the class (Layouts::canon), its class, and whether it is
// a public base class subobject of the object (AccessView::subAccess, [class.paths]/1).
struct DynSub {
  Sub sub;
  u32 path[kMaxPath] = {};
  u32 pathN = 0;
  ClassId cls{};
  bool pub = false;
};

// A polymorphic class and its base class subobjects, each once, in Program::dynSubs (DynClass).
struct DynClass {
  ClassId cls{};
  u32 from = 0, n = 0;
};

// The tables of the polymorphic classes (Program::dynClasses, dynSubs).
struct Tables {
  const Vec<DynClass>* classes;
  const Vec<DynSub>* subs;
  const DynClass* find(ClassId c) const {
    for (u32 i = 0; i < classes->n; i++)
      if ((*classes)[i].cls == c) return &(*classes)[i];
    return nullptr;
  }
  const DynSub& sub(const DynClass& m, u32 i) const { return (*subs)[m.from + i]; }
};

inline bool samePath(const u32* a, u32 an, const u32* b, u32 bn) {
  if (an != bn) return false;
  for (u32 i = 0; i < an; i++)
    if (a[i] != b[i]) return false;
  return true;
}

// The subobject `s` of an object of the class of the subobject `x`, as a subobject of the object
// (within): one in a virtual base class subobject is the object's ([class.mi]/6); one in the
// non-virtual part at the path from `x`.
inline Sub within(const Sub& x, const Sub& s) {
  if (s.virt.v != NONE) return s;
  Sub r;
  r.virt = x.virt;
  r.path = x.path;
  for (u32 i = 0; i < s.path.n && r.path.n < 32; i++) r.path.k[r.path.n++] = s.path.k[i];
  return r;
}

// The object itself, of class `m.cls`, as a candidate of the first step (self).
inline DynSub self(const DynClass& m) {
  DynSub d;
  d.cls = m.cls;
  d.pub = true;
  return d;
}

// Whether the subobject `x` (or the most derived object) is derived from the subobject at the canonical
// path `sp`, by the table of its class; with `pub`, also as a public base class subobject of it
// (derives).
inline bool derives(const Tables& T, const DynClass& m, const DynSub& x, const u32* sp, u32 spN, bool pub) {
  const DynClass* c = T.find(x.cls);
  if (!c) return false;
  for (u32 i = 0; i < m.n; i++) {
    const DynSub& g = T.sub(m, i);
    if (!samePath(g.path, g.pathN, sp, spN)) continue;
    for (u32 j = 0; j < c->n; j++) {
      const DynSub& e = T.sub(*c, j);
      if (within(x.sub, e.sub) == g.sub && (!pub || e.pub)) return true;
    }
  }
  return false;
}

// The second step of [expr.dynamic.cast]/9 (cross): the subobject at `sp` is a public base class
// subobject of the most derived object, which has one base class subobject of class `c`, public: its
// path in `out`.
inline bool cross(const Tables& T, const DynClass& m, const u32* sp, u32 spN, ClassId c, const DynSub*& out) {
  bool pubS = false;
  for (u32 i = 0; i < m.n; i++) {
    const DynSub& g = T.sub(m, i);
    if (samePath(g.path, g.pathN, sp, spN) && g.pub) pubS = true;
  }
  if (!pubS) return false;
  const DynSub* f = nullptr;
  u32 count = 0;
  for (u32 i = 0; i < m.n; i++)
    if (T.sub(m, i).cls == c) {
      f = &T.sub(m, i);
      count++;
    }
  if (count != 1 || !f->pub) return false;
  out = f;
  return true;
}

// [expr.dynamic.cast]/9 (cast): the run-time check of a cast of a pointer to the subobject at the
// canonical path `sp` of the most derived object, of class `m.cls`, to a pointer to class `c`: true with
// the canonical path of the result in `out`, `outN` (empty for the object itself), or false when it
// fails (/10). First, the one `c` object derived from the subobject, if there is one and it is a public
// base class subobject of it; otherwise the second step.
inline bool cast(const Tables& T, const DynClass& m, const u32* sp, u32 spN, ClassId c, u32* out, u32& outN) {
  DynSub me = self(m);
  const DynSub* one = nullptr;
  u32 count = 0;
  if (me.cls == c && derives(T, m, me, sp, spN, false)) {
    one = &me;
    count++;
  }
  for (u32 i = 0; i < m.n; i++) {
    const DynSub& x = T.sub(m, i);
    if (x.cls == c && derives(T, m, x, sp, spN, false)) {
      one = &x;
      count++;
    }
  }
  const DynSub* r = nullptr;
  if (count == 1 && derives(T, m, *one, sp, spN, true)) r = one;
  else if (!cross(T, m, sp, spN, c, r)) return false;
  outN = r->pathN;
  for (u32 i = 0; i < outN; i++) out[i] = r->path[i];
  return true;
}

}  // namespace lang::dyncast
