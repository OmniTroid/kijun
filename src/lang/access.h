#pragma once
#include "lang.h"

// Accessibility of base classes and of their members ([class.access.base], [class.protected]),
// for single non-virtual inheritance. Mirrors formal/Cxx/Sema/Access.lean; the parser uses it for
// member types and semantic analysis for every other member, each with its own view.
namespace lang {
using lookup::ClassId;

// What the rules need to know: the direct base class of each class and the access of its
// base-specifier; and the classes of which the point of use R occurs in a direct member.
struct AccessView {
  virtual bool base(ClassId c, ClassId& b, Access& a) const = 0;
  virtual bool isIn(ClassId c) const = 0;          // R occurs in a direct member of class c
  virtual u32 inMemberN() const = 0;            // the classes of which it does
  virtual ClassId inMember(u32 i) const = 0;
  virtual bool any() const { return false; }   // any member can be named (checked again later)

  // The classes from `c` up its chain of base classes, `c` first.
  u32 chain(ClassId c, ClassId* out, u32 max) const {
    u32 n = 0;
    for (u32 fuel = 1000; fuel > 0 && n < max; fuel--) {
      out[n++] = c;
      ClassId b;
      Access a;
      if (!base(c, b, a)) break;
      c = b;
    }
    return n;
  }
  // The number of base class hops from `d` up to `b`, or NONE.
  u32 steps(ClassId d, ClassId b) const {
    ClassId cs[64];
    u32 n = chain(d, cs, 64);
    for (u32 i = 0; i < n; i++)
      if (cs[i] == b) return i;
    return NONE;
  }
  // `d` is derived, directly or indirectly, from `b` ([class.derived.general]/2).
  bool derived(ClassId d, ClassId b) const { return d != b && steps(d, b) != NONE; }
  // [class.access.base]/1: the access of a member declared in `decl` with access `acc` as a
  // member of `x`: public, protected or private, or -1 where it is not accessible as a member.
  static int inherit(int inner, Access spec) {
    if (inner == (int)Access::Public) return (int)spec;
    if (inner == (int)Access::Protected) return spec == Access::Public ? (int)Access::Protected : (int)spec;
    return -1;
  }
  int memberAs(ClassId decl, Access acc, ClassId x, u32 fuel = 1000) const {
    if (fuel == 0) return -1;
    if (x == decl) return (int)acc;
    ClassId b;
    Access spec;
    if (!base(x, b, spec)) return -1;
    return inherit(memberAs(decl, acc, b, fuel - 1), spec);
  }
  static bool nonPublic(int a) { return a == (int)Access::Private || a == (int)Access::Protected; }
  // [class.access.base]/4: the base class `b` of `n` is accessible at R. A class is accessible
  // as itself.
  bool baseAccessible(ClassId b, ClassId n, u32 fuel = 1000) const {
    if (fuel == 0) return false;
    if (b == n || any()) return true;
    int inv = memberAs(b, Access::Public, n);
    if (inv == (int)Access::Public) return true;
    if (isIn(n) && nonPublic(inv)) return true;
    for (u32 i = 0; i < inMemberN(); i++) {
      ClassId p = inMember(i);
      if (derived(p, n) && nonPublic(memberAs(b, Access::Public, p))) return true;
    }
    // a class S between n and b, with b accessible in S and S accessible in n
    ClassId cs[64];
    u32 cn = chain(n, cs, 64);
    for (u32 i = 1; i < cn && cs[i] != b; i++)
      if (baseAccessible(b, cs[i], fuel - 1) && baseAccessible(cs[i], n, fuel - 1)) return true;
    return false;
  }
  // [class.access.base]/5: a member declared in `decl` with access `acc` is accessible at R
  // when designated in class `n`.
  bool memberAccessible(ClassId decl, Access acc, ClassId n, u32 fuel = 1000) const {
    if (fuel == 0) return false;
    int a = memberAs(decl, acc, n);
    if (any() || a == (int)Access::Public) return true;
    if (a == (int)Access::Private && isIn(n)) return true;
    if (a == (int)Access::Protected) {
      if (isIn(n)) return true;
      for (u32 i = 0; i < inMemberN(); i++) {
        ClassId p = inMember(i);
        if (derived(p, n) && memberAs(decl, acc, p) >= 0) return true;
      }
    }
    // a base class B of n, up to decl, accessible at R, in which it is accessible
    ClassId cs[64];
    u32 cn = chain(n, cs, 64);
    for (u32 i = 1; i < cn; i++) {
      if (baseAccessible(cs[i], n) && memberAccessible(decl, acc, cs[i], fuel - 1)) return true;
      if (cs[i] == decl) break;
    }
    return false;
  }
  // [class.protected]/1: a non-static member that is a protected member of its designating
  // class `n`, named with an object expression of class `obj`, needs a class C of which R occurs
  // in a direct member, of which it is a member, with `obj` C or derived from C.
  bool protectedOk(ClassId decl, Access acc, ClassId n, ClassId obj) const {
    if (any() || memberAs(decl, acc, n) != (int)Access::Protected) return true;
    for (u32 i = 0; i < inMemberN(); i++) {
      ClassId c = inMember(i);
      if (memberAs(decl, acc, c) >= 0 && (obj == c || derived(obj, c))) return true;
    }
    return false;
  }
};

}  // namespace lang
