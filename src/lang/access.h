#pragma once
#include "lang.h"

// Accessibility of base classes and of their members ([class.access.base], [class.paths],
// [class.protected]), and the base class subobjects of a class ([class.mi]/4): each class has a list
// of direct base classes, some of them virtual; each occurrence of a non-virtual base class in the
// lattice of bases is a distinct base class subobject, and each virtual base class one subobject
// shared by all that have it as a virtual base class (/6). The access rules follow the paths of
// base-specifiers ([class.paths]/1); a subobject is identified by `Sub`. Mirrors
// formal/Cxx/Sema/Access.lean; the parser uses it for member types and semantic analysis for every
// other member, each with its own view.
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

// A subobject of an object of a class `d` that is `d`'s object or one of its base class subobjects
// ([class.mi]/4, /6, /7; Sub in Access.lean): the virtual base class whose subobject it is or is in
// (NONE if it is in none), and the path of non-virtual base-specifiers from there, or from `d`.
struct Sub {
  ClassId virt{};
  BasePath path;
  bool operator==(const Sub& o) const { return virt == o.virt && path == o.path; }
};

// What the rules need to know: the direct base classes of each class in the order of their
// base-specifiers, with the access of each, and which are virtual; and the classes of which the point
// of use R occurs in a direct member.
struct AccessView {
  virtual u32 baseCount(ClassId c) const = 0;
  virtual bool baseAt(ClassId c, u32 i, ClassId& b, Access& a) const = 0;
  // The base-specifier `i` of class `c` contains `virtual` ([class.mi]/4).
  virtual bool isVirtualBase(ClassId c, u32 i) const { (void)c; (void)i; return false; }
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
  // Every path from `d` to its base class subobjects of class `b`, in the order of `paths`.
  void allPaths(ClassId d, ClassId b, Vec<BasePath>& out, const BasePath& pre = BasePath{}, u32 fuel = 1000) const {
    if (fuel == 0) return;
    if (d == b) out.push(pre);
    u32 nb = baseCount(d);
    for (u32 i = 0; i < nb; i++) {
      BasePath p = pre;
      if (p.n < 32) p.k[p.n++] = i;
      allPaths(baseClass(d, i), b, out, p, fuel - 1);
    }
  }
  // A subobject of an object of the direct base class `b`, the base-specifier `k` of `d`, as a
  // subobject of `d`'s object (Sub.under).
  static Sub under(const Sub& s, bool virt, ClassId b, u32 k) {
    if (s.virt.v != NONE) return s;
    Sub r;
    if (virt) {
      r.virt = b;
      r.path = s.path;
    } else {
      r.path.k[0] = k;
      r.path.n = 1;
      for (u32 i = 0; i < s.path.n && r.path.n < 32; i++) r.path.k[r.path.n++] = s.path.k[i];
    }
    return r;
  }
  // The subobject of an object of class `d` reached by the path of base-specifiers `p` (View.subOf).
  Sub subOf(ClassId d, const BasePath& p) const {
    Sub s;
    ClassId x = d;
    for (u32 i = 0; i < p.n; i++) {
      ClassId b;
      Access a;
      if (!baseAt(x, p.k[i], b, a)) return s;
      if (isVirtualBase(x, p.k[i])) {
        s = Sub{};
        s.virt = b;
      } else if (s.path.n < 32) {
        s.path.k[s.path.n++] = p.k[i];
      }
      x = b;
    }
    return s;
  }
  // The class of the subobject `s` of an object of class `d` (View.classOf).
  ClassId classOf(ClassId d, const Sub& s) const { return follow(s.virt.v != NONE ? s.virt : d, s.path); }
  // Whether `w` is a virtual base class of class `d`, direct or indirect (View.virtualClasses).
  bool hasVirtual(ClassId d, ClassId w) const {
    Vec<ClassId> cl;
    closure(d, cl);
    bool r = false;
    for (u32 i = 0; i < cl.n && !r; i++) {
      u32 nb = baseCount(cl[i]);
      for (u32 k = 0; k < nb; k++)
        if (isVirtualBase(cl[i], k) && baseClass(cl[i], k) == w) r = true;
    }
    free(cl.p);
    return r;
  }
  static bool prefixOf(const BasePath& a, const BasePath& b) {
    if (a.n > b.n) return false;
    for (u32 i = 0; i < a.n; i++)
      if (a.k[i] != b.k[i]) return false;
    return true;
  }
  // The subobject `x` of an object of class `d` is a base class subobject of its subobject `y`
  // (View.isBaseSub).
  bool isBaseSub(ClassId d, const Sub& x, const Sub& y) const {
    if (x == y) return false;
    if (x.virt.v != NONE) return (y.virt == x.virt && prefixOf(y.path, x.path)) || hasVirtual(classOf(d, y), x.virt);
    return y.virt.v == NONE && prefixOf(y.path, x.path);
  }
  // The number of base class subobjects of class `b` of an object of class `d`, each once however
  // many paths reach it, and in `first` the first path (View.subs).
  u32 subs(ClassId d, ClassId b, BasePath* first = nullptr) const {
    Vec<BasePath> ps;
    allPaths(d, b, ps);
    Vec<Sub> seen;
    for (u32 i = 0; i < ps.n; i++) {
      Sub s = subOf(d, ps[i]);
      bool dup = false;
      for (u32 j = 0; j < seen.n; j++) dup |= seen[j] == s;
      if (!dup) seen.push(s);
    }
    if (first && ps.n > 0) *first = ps[0];
    u32 n = seen.n;
    free(ps.p);
    free(seen.p);
    return n;
  }
  // The path from `d` to its base class subobject of class `b`, if there is exactly one such subobject
  // (View.path?): a virtual base reached by several paths is one ([class.mi]/6).
  bool path(ClassId d, ClassId b, BasePath& out) const { return subs(d, b, &out) == 1; }
  // A path from `d` to its virtual base class subobject of class `w`, whatever other subobjects of class
  // `w` it has (View.virtualPath?).
  bool virtualPath(ClassId d, ClassId w, BasePath& out) const {
    Vec<BasePath> ps;
    allPaths(d, w, ps);
    bool r = false;
    for (u32 i = 0; i < ps.n && !r; i++) {
      Sub s = subOf(d, ps[i]);
      if (s.virt == w && s.path.n == 0) {
        out = ps[i];
        r = true;
      }
    }
    free(ps.p);
    return r;
  }
  // `b` is a virtual base class of `d` or a base class of one ([class.mi]/4; View.transitivelyVirtual).
  bool transitivelyVirtual(ClassId d, ClassId b) const {
    Vec<BasePath> ps;
    allPaths(d, b, ps);
    bool r = false;
    for (u32 i = 0; i < ps.n && !r; i++) r = subOf(d, ps[i]).virt.v != NONE;
    free(ps.p);
    return r;
  }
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
  // The access of an invented public member of the base class subobject reached from `d` by the path
  // `p`, as a member of `d` ([class.access.base]/1 through each base-specifier; View.pathAccess), or -1.
  int pathAccess(ClassId d, const BasePath& p, u32 from = 0) const {
    if (from >= p.n) return (int)Access::Public;
    ClassId b;
    Access spec;
    if (!baseAt(d, p.k[from], b, spec)) return -1;
    return inherit(pathAccess(b, p, from + 1), spec);
  }
  // The access of the base class subobject `s` of an object of class `d`: that of the path to it that
  // gives most access ([class.paths]/1; View.subAccess); public makes it a public base class subobject
  // ([expr.dynamic.cast]/9).
  int subAccess(ClassId d, const Sub& s) const {
    Vec<BasePath> ps;
    allPaths(d, classOf(d, s), ps);
    int r = -1;
    for (u32 i = 0; i < ps.n; i++)
      if (subOf(d, ps[i]) == s) r = more(r, pathAccess(d, ps[i]));
    free(ps.p);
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
