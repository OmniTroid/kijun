#pragma once
#include "lang.h"

// Accessibility of base classes and of their members ([class.access.base], [class.paths],
// [class.protected]), for non-virtual inheritance: each class has a list of direct base classes, and
// each occurrence of a class in the lattice of bases is a distinct base class subobject
// ([class.mi]/4), reached by a path of base-specifiers. Mirrors formal/Cxx/Sema/Access.lean; the
// parser uses it for member types and semantic analysis for every other member, each with its own
// view.
namespace lang {
using lookup::ClassId;

// A path of base-specifiers from a class to one of its base class subobjects: the index of the
// base-specifier followed at each step, which is also the index of the base class subobject among
// the subobjects of the class on the way (View.paths in Access.lean).
struct BasePath {
  u32 k[32] = {};
  u32 n = 0;
  bool operator==(const BasePath& o) const {
    if (n != o.n) return false;
    for (u32 i = 0; i < n; i++)
      if (k[i] != o.k[i]) return false;
    return true;
  }
};

// What the rules need to know: the direct base classes of each class in the order of their
// base-specifiers, with the access of each; and the classes of which the point of use R occurs in a
// direct member.
struct AccessView {
  virtual u32 baseCount(ClassId c) const = 0;
  virtual bool baseAt(ClassId c, u32 i, ClassId& b, Access& a) const = 0;
  virtual bool isIn(ClassId c) const = 0;          // R occurs in a direct member of class c
  virtual u32 inMemberN() const = 0;            // the classes of which it does
  virtual ClassId inMember(u32 i) const = 0;
  virtual bool any() const { return false; }   // any member can be named (checked again later)

  ClassId baseClass(ClassId c, u32 i) const {
    ClassId b;
    Access a;
    return baseAt(c, i, b, a) ? b : ClassId{};
  }
  // The number of paths from `d` to its base class subobjects of class `b` (`[]` for `d` itself),
  // and the first of them in `first` (depth first, in declaration order).
  u32 paths(ClassId d, ClassId b, BasePath* first = nullptr, u32 fuel = 1000) const {
    if (fuel == 0) return 0;
    u32 count = 0;
    if (d == b) {
      if (first) first->n = 0;
      count++;
    }
    u32 nb = baseCount(d);
    for (u32 i = 0; i < nb; i++) {
      BasePath sub;
      u32 c = paths(baseClass(d, i), b, count == 0 && first ? &sub : nullptr, fuel - 1);
      if (c > 0 && count == 0 && first) {
        first->n = 0;
        first->k[first->n++] = i;
        for (u32 j = 0; j < sub.n && first->n < 32; j++) first->k[first->n++] = sub.k[j];
      }
      count += c;
    }
    return count;
  }
  // `d` is derived, directly or indirectly, from `b` ([class.derived.general]/2).
  bool derived(ClassId d, ClassId b) const { return d != b && paths(d, b) > 0; }
  // The path from `d` to its base class subobject of class `b`, if there is exactly one.
  bool path(ClassId d, ClassId b, BasePath& out) const { return paths(d, b, &out) == 1; }
  // The classes `c` and its base classes, each once, `c` first, then depth first in declaration
  // order (View.closure).
  void closure(ClassId c, Vec<ClassId>& out) const {
    Vec<ClassId> todo;
    todo.push(c);
    for (u32 fuel = 1000; fuel > 0 && todo.n > 0; fuel--) {
      ClassId x = todo[0];
      // pop the front
      for (u32 i = 1; i < todo.n; i++) todo[i - 1] = todo[i];
      todo.n--;
      bool seen = false;
      for (u32 i = 0; i < out.n; i++) seen |= out[i] == x;
      if (seen) continue;
      out.push(x);
      u32 nb = baseCount(x);
      // its bases before the rest, in order
      Vec<ClassId> next;
      for (u32 i = 0; i < nb; i++) next.push(baseClass(x, i));
      for (u32 i = 0; i < todo.n; i++) next.push(todo[i]);
      free(todo.p);
      todo = next;
    }
    free(todo.p);
  }
  // The classes of the subobjects of an object of class `c`: `c`, then those of each direct base
  // class in turn (View.lattice).
  void lattice(ClassId c, Vec<ClassId>& out, u32 fuel = 1000) const {
    if (fuel == 0) return;
    out.push(c);
    u32 nb = baseCount(c);
    for (u32 i = 0; i < nb; i++) lattice(baseClass(c, i), out, fuel - 1);
  }
  // The class reached from `d` by the path `p`.
  ClassId follow(ClassId d, const BasePath& p) const {
    for (u32 i = 0; i < p.n; i++) d = baseClass(d, p.k[i]);
    return d;
  }

  // [class.access.base]/1: the access of a member declared in `decl` with access `acc` as a
  // member of `x`: public, protected or private, or -1 where it is not accessible as a member.
  static int inherit(int inner, Access spec) {
    if (inner == (int)Access::Public) return (int)spec;
    if (inner == (int)Access::Protected) return spec == Access::Public ? (int)Access::Protected : (int)spec;
    return -1;
  }
  // The greater of two accesses, public over protected over private over none ([class.paths]/1).
  static int rankOf(int a) {
    if (a == (int)Access::Public) return 3;
    if (a == (int)Access::Protected) return 2;
    if (a == (int)Access::Private) return 1;
    return 0;
  }
  static int more(int a, int b) { return rankOf(a) >= rankOf(b) ? a : b; }
  // Through each base-specifier by /1, and of the several paths the one that gives most access
  // ([class.paths]/1).
  int memberAs(ClassId decl, Access acc, ClassId x, u32 fuel = 1000) const {
    if (fuel == 0) return -1;
    if (x == decl) return (int)acc;
    int r = -1;
    u32 nb = baseCount(x);
    for (u32 i = 0; i < nb; i++) {
      ClassId b;
      Access spec;
      baseAt(x, i, b, spec);
      r = more(r, inherit(memberAs(decl, acc, b, fuel - 1), spec));
    }
    return r;
  }
  static bool nonPublic(int a) { return a == (int)Access::Private || a == (int)Access::Protected; }
  // The proper base classes of `n` derived from `b` (View.between).
  void between(ClassId n, ClassId b, Vec<ClassId>& out) const {
    Vec<ClassId> cl;
    closure(n, cl);
    for (u32 i = 1; i < cl.n; i++)
      if (cl[i] != b && derived(cl[i], b)) out.push(cl[i]);
    free(cl.p);
  }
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
    // a class S, a base of n derived from b, with b accessible in S and S accessible in n
    Vec<ClassId> ss;
    between(n, b, ss);
    bool r = false;
    for (u32 i = 0; i < ss.n && !r; i++)
      r = baseAccessible(b, ss[i], fuel - 1) && baseAccessible(ss[i], n, fuel - 1);
    free(ss.p);
    return r;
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
    // a base class B of n, decl or derived from it, accessible at R, in which it is accessible
    Vec<ClassId> bs;
    between(n, decl, bs);
    if (n != decl) bs.push(decl);
    bool r = false;
    for (u32 i = 0; i < bs.n && !r; i++) r = baseAccessible(bs[i], n) && memberAccessible(decl, acc, bs[i], fuel - 1);
    free(bs.p);
    return r;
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
