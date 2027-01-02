#pragma once
#include "access.h"

// Implicit conversion sequences as values, their ranking ([over.best.ics], [over.ics.rank]), and
// the selection of the best viable function ([over.match.best]) by a tournament (MODEL.md
// section 7). Mirrors formal/Cxx/Sema/Overload.lean: semantic analysis forms the sequences, this
// header only compares them. Each rule of [over.ics.rank] is one function, in the draft's order.
namespace lang::overload {

// [over.ics.scs]/3, Table: the rank of a conversion.
enum class Rank : u8 { Exact, Promotion, Conversion };

// Which promotion an integral promotion of an unscoped enumeration with a fixed underlying type is
// ([conv.prom]/4, [over.ics.rank]/4.2).
enum class EnumProm : u8 { Other, ToUnderlying, ToPromotedUnderlying };

// A pointer conversion ([conv.ptr]): a null pointer conversion (/1), to a pointer to void (/2), or
// to a pointer to a base class (/3).
enum class PtrConv : u8 { Null, ToVoid, ToBase };

// The conversions of [over.ics.scs], Table, other than the Lvalue Transformations.
enum class ConvKind : u8 { Qual, IntProm, FpProm, IntConv, FpConv, FpIntConv, Ptr, MemPtr, Bool, DerivedToBase };

struct Conv {
  ConvKind kind = ConvKind::Qual;
  EnumProm enumProm = EnumProm::Other;   // IntProm
  PtrConv ptr = PtrConv::Null;           // Ptr
  bool fromPointer = false;              // Bool: from a pointer or a pointer to member
  // MemPtr: with `toDerived` from a pointer to member of class `b` to one of its derived class `d`
  // ([conv.mem]/2; MemPtrConv.toDerived in Overload.lean), without it the null member pointer
  // conversion (/1)
  bool toDerived = false;
  // Ptr ToBase and DerivedToBase: the class `d` and its base class `b`, ambiguous or not
  // ([over.best.ics.general]/7, [over.ics.ref]/1), with the view of the classes at the point, which
  // gives the base classes of `b` by which [over.ics.rank]/4.4 compares two such conversions
  // (Conv.above in Overload.lean, a function of `b` at the point, so not compared); MemPtr toDerived
  // likewise, the base classes of `d` ([over.ics.rank]/4.5), ambiguous, inaccessible or virtual
  lookup::ClassId d, b;
  const AccessView* view = nullptr;
  bool operator==(const Conv& o) const {
    return kind == o.kind && enumProm == o.enumProm && ptr == o.ptr && fromPointer == o.fromPointer &&
           toDerived == o.toDerived && d == o.d && b == o.b;
  }
  Rank rank() const {
    if (kind == ConvKind::Qual) return Rank::Exact;
    if (kind == ConvKind::IntProm || kind == ConvKind::FpProm) return Rank::Promotion;
    return Rank::Conversion;
  }
};

// One conversion of a sequence, with the types it converts from and to.
struct Step {
  Conv conv;
  TypeId src = 0, dst = 0;
  bool operator==(const Step& o) const { return conv == o.conv && src == o.src && dst == o.dst; }
};

// A reference binding ([dcl.init.ref], [over.ics.ref]).
struct Binding {
  bool c = false;     // the referenced type is const-qualified
  TypeId ty = 0;      // and is this type
  bool rvalueRef = false;
  bool toRvalue = false;
  bool implicitObject = false;   // of a non-static member function without a ref-qualifier
  bool operator==(const Binding& o) const {
    return c == o.c && ty == o.ty && rvalueRef == o.rvalueRef && toRvalue == o.toRvalue && implicitObject == o.implicitObject;
  }
};

// A standard conversion sequence ([over.ics.scs]): the type after the Lvalue Transformation, the
// conversions in canonical order, and the reference binding it includes.
struct Scs {
  TypeId src = 0;
  Step steps[3];
  u32 n = 0;
  bool hasRef = false;
  Binding ref;
  // The sequence for the implicit object parameter of a static member function, or for a contrived
  // object argument ([over.call.func]/3): neither better nor worse than any other standard
  // conversion sequence ([over.best.ics.general]/8).
  bool anyObject = false;
  void push(const Step& s) {
    if (n < 3) steps[n++] = s;
  }
  // [over.ics.scs]/3: the worst rank of its conversions; a reference binding and the identity
  // have Exact Match rank.
  Rank rank() const {
    Rank r = Rank::Exact;
    for (u32 i = 0; i < n; i++)
      if (static_cast<u8>(steps[i].conv.rank()) > static_cast<u8>(r)) r = steps[i].conv.rank();
    return r;
  }
  // The type it yields, the cv-unqualified referenced type for a reference binding (/3.2.5).
  TypeId yields() const { return hasRef ? ref.ty : n > 0 ? steps[n - 1].dst : src; }
  bool has(bool (*p)(const Conv&)) const {
    for (u32 i = 0; i < n; i++)
      if (p(steps[i].conv)) return true;
    return false;
  }
};

// An implicit conversion sequence ([over.best.ics.general]/3): standard, or user-defined by the constructor
// `idx` of class `cls` or by the aggregate initialization of class `cls`, with `s` its second
// standard conversion sequence ([over.ics.user]), or the ambiguous conversion sequence of an
// argument that several user-defined conversions convert, none of them best
// ([over.best.ics.general]/12). The subset forms no ellipsis conversion sequence (see Overload.lean).
enum class User : u8 { None, Ctor, Aggregate, Ambiguous };
struct Ics {
  User user = User::None;
  lookup::ClassId cls;
  u32 idx = 0;
  Scs s;
};

// ---- [conv.qual] on the subset's types ----

// One level of a qualification-decomposition ([conv.qual]/1): a pointer (cls none) or a pointer to
// member of class `cls`, and whether the next cv is const.
struct Level { lookup::ClassId cls; bool c; };
inline TypeId decompose(const Types& types, TypeId t, Vec<Level>& out) {
  for (;;) {
    const Type& x = types[t];
    if (x.kind == TyKind::Ptr) out.push(Level{lookup::ClassId{}, x.c});
    else if (x.kind == TyKind::MemPtr) out.push(Level{x.cls, x.c});
    else return t;
    t = x.inner;
  }
}
// [conv.qual]/2: similar types.
inline bool similar(const Types& types, TypeId a, TypeId b) {
  Vec<Level> la, lb;
  bool r = decompose(types, a, la) == decompose(types, b, lb) && la.n == lb.n;
  for (u32 i = 0; r && i < la.n; i++) r = la[i].cls == lb[i].cls;
  free(la.p);
  free(lb.p);
  return r;
}
// [conv.qual]/3: a prvalue of type `a` converts to `b`: similar, every cv of `b` contains that of
// `a`, and where `b` adds const at a level, every level above it in `b` is const.
inline bool qualConv(const Types& types, TypeId a, TypeId b) {
  Vec<Level> la, lb;
  bool r = decompose(types, a, la) == decompose(types, b, lb) && la.n == lb.n;
  bool constAbove = true;
  for (u32 i = 0; r && i < la.n; i++) {
    r = la[i].cls == lb[i].cls && (lb[i].c || !la[i].c) && (la[i].c == lb[i].c || constAbove);
    constAbove = constAbove && lb[i].c;
  }
  free(la.p);
  free(lb.p);
  return r;
}

// The type of a qualification-decomposition ([conv.qual]/1): the levels `l` (from `from`, `n` of them) over `u`
// (Overload.compose).
inline TypeId compose(Types& mut, const Level* l, u32 n, TypeId u) {
  for (u32 i = n; i > 0; i--) {
    const Level& x = l[i - 1];
    u = x.cls.v == lookup::ClassId{}.v ? mut.ptr(x.c, u) : mut.memPtr(x.cls, x.c, u);
  }
  return u;
}
// [expr.const.cast]/3: an object pointer type ([basic.compound]/3) or a pointer to data member type
// (Overload.objectPtr).
inline bool objectPtr(const Types& types, TypeId t) {
  const Type& x = types[t];
  if (x.kind == TyKind::Ptr) return types[x.inner].kind != TyKind::Func;
  return x.kind == TyKind::MemPtr;
}
// [expr.const.cast]/3: similar object pointer or pointer to data member types with the same levels
// (Overload.constCastable).
inline bool constCastable(const Types& types, TypeId a, TypeId b) {
  return objectPtr(types, a) && objectPtr(types, b) && similar(types, a, b);
}
// [expr.const.cast]/6: a conversion from `a` to `b` casts away constness: different types and, for some `n` up
// to the levels of both, no qualification conversion from `a` to the type with `a`'s levels and `U` and `b`'s
// qualifications at its first `n` levels (Overload.castsAwayConst).
inline bool castsAwayConst(const Types& types, Types& mut, TypeId a, TypeId b) {
  if (a == b) return false;
  Vec<Level> la, lb;
  TypeId ua = decompose(types, a, la);
  decompose(types, b, lb);
  bool r = false;
  u32 m = la.n < lb.n ? la.n : lb.n;
  for (u32 n = 0; n <= m && !r; n++) {
    Vec<Level> l3;
    for (u32 i = 0; i < la.n; i++) l3.push(Level{la[i].cls, i < n ? lb[i].c : la[i].c});
    r = !qualConv(types, a, compose(mut, l3.p, l3.n, ua));
    free(l3.p);
  }
  free(la.p);
  free(lb.p);
  return r;
}
// [expr.cast]/4: the type of the static_cast of a static_cast followed by a const_cast: `to` with the
// qualification of `from` added at each level the two have in common (Overload.addConstOf).
inline TypeId addConstOf(const Types& types, Types& mut, TypeId to, TypeId from) {
  const Type t = types[to], f = types[from];   // copies: interning may move the table
  if (t.kind == TyKind::Ptr && f.kind == TyKind::Ptr)
    return mut.ptr(t.c || f.c, addConstOf(types, mut, t.inner, f.inner));
  if (t.kind == TyKind::MemPtr && f.kind == TyKind::MemPtr)
    return mut.memPtr(t.cls, t.c || f.c, addConstOf(types, mut, t.inner, f.inner));
  return to;
}

// ---- [over.ics.rank]/4 ----

inline bool isPtrToBool(const Conv& c) { return c.kind == ConvKind::Bool && c.fromPointer; }
inline bool isToUnderlying(const Conv& c) { return c.kind == ConvKind::IntProm && c.enumProm == EnumProm::ToUnderlying; }
inline bool isToPromotedUnderlying(const Conv& c) {
  return c.kind == ConvKind::IntProm && c.enumProm == EnumProm::ToPromotedUnderlying;
}
// /4.4: the derived-to-base conversion of the sequence: of a pointer or not, to void or not, and
// the base class with the view that knows its base classes.
struct ToBase { bool found = false, pointer = false, toVoid = false; lookup::ClassId b; const AccessView* view = nullptr; };
inline ToBase toBase(const Scs& s) {
  ToBase r;
  for (u32 i = 0; i < s.n && !r.found; i++) {
    const Conv& c = s.steps[i].conv;
    if (c.kind == ConvKind::Ptr && c.ptr == PtrConv::ToBase) r = ToBase{true, true, false, c.b, c.view};
    else if (c.kind == ConvKind::Ptr && c.ptr == PtrConv::ToVoid) r = ToBase{true, true, true, {}, nullptr};
    else if (c.kind == ConvKind::DerivedToBase) r = ToBase{true, false, false, c.b, c.view};
  }
  return r;
}
// /4.5: the pointer-to-member conversion of the sequence to a derived class: the target, with the view
// that gives its base classes (Scs.toDerived).
struct ToDerived { bool found = false; lookup::ClassId d; const AccessView* view = nullptr; };
inline ToDerived toDerived(const Scs& s) {
  for (u32 i = 0; i < s.n; i++) {
    const Conv& c = s.steps[i].conv;
    if (c.kind == ConvKind::MemPtr && c.toDerived) return ToDerived{true, c.d, c.view};
  }
  return ToDerived{};
}
// [over.ics.rank]/4 for sequences of the same rank: whether `a` is the better conversion.
inline bool para4(const Scs& a, const Scs& b) {
  // /4.1: not converting a pointer or a pointer to member to bool is better than doing so
  if (!a.has(isPtrToBool) && b.has(isPtrToBool)) return true;
  // /4.2: the promotion of an enumeration with a fixed underlying type to it beats the one to the
  // promoted underlying type
  if (a.has(isToUnderlying) && b.has(isToPromotedUnderlying)) return true;
  // /4.3 never applies: the standard floating-point types have distinct ranks ([conv.rank]/2)
  // /4.4, /4.5, for one source: B* to A* beats B* to void* (/4.4); a conversion to a base derived from
  // the other's target beats it (/4.5)
  ToBase x = toBase(a), y = toBase(b);
  if (x.found && y.found && x.pointer && y.pointer && !x.toVoid && y.toVoid) return true;
  if (x.found && y.found && !x.toVoid && !y.toVoid && x.pointer == y.pointer && x.view && x.view->derived(x.b, y.b))
    return true;
  // /4.5: A::* to B::* beats A::* to C::*: the target of `b` is derived from that of `a`
  ToDerived u = toDerived(a), w = toDerived(b);
  return u.found && w.found && w.view && w.view->derived(w.d, u.d);
}

// ---- [over.ics.rank]/3.2, in order ----

// /3.2.1: `a` is a proper subsequence of `b`, without Lvalue Transformations.
inline bool properSub(const Scs& a, const Scs& b) {
  if (a.n >= b.n) return false;
  u32 j = 0;
  for (u32 i = 0; i < b.n && j < a.n; i++)
    if (a.steps[j] == b.steps[i]) j++;
  return j == a.n;
}
// /3.2.2
inline bool rankRule(const Scs& a, const Scs& b) {
  return static_cast<u8>(a.rank()) < static_cast<u8>(b.rank()) || (a.rank() == b.rank() && para4(a, b));
}
// /3.2.3: an rvalue reference bound to an rvalue beats an lvalue reference, neither of an implicit
// object parameter without a ref-qualifier.
inline bool rvalueRule(const Scs& a, const Scs& b) {
  return a.hasRef && b.hasRef && !a.ref.implicitObject && !b.ref.implicitObject && a.ref.rvalueRef && a.ref.toRvalue &&
         !b.ref.rvalueRef;
}
// /3.2.4 (S92, functionRule in Overload.lean): `a` binds an lvalue reference to an lvalue of function type, `b` an rvalue
// reference to one.
inline bool functionRule(const Types& types, const Scs& a, const Scs& b) {
  return a.hasRef && b.hasRef && types[a.ref.ty].kind == TyKind::Func && types[b.ref.ty].kind == TyKind::Func &&
         !a.ref.rvalueRef && !a.ref.toRvalue && b.ref.rvalueRef && !b.ref.toRvalue;
}
// /3.2.5: differ only in the qualification conversion, yielding similar types T1 != T2 with
// const T2 reference-compatible with T1.
inline bool qualRule(const Types& types, Types& mut, const Scs& a, const Scs& b) {
  u32 i = 0, j = 0;
  for (;;) {
    while (i < a.n && a.steps[i].conv.kind == ConvKind::Qual) i++;
    while (j < b.n && b.steps[j].conv.kind == ConvKind::Qual) j++;
    if (i == a.n || j == b.n) break;
    if (!(a.steps[i] == b.steps[j])) return false;
    i++;
    j++;
  }
  if (i != a.n || j != b.n) return false;
  TypeId t1 = a.yields(), t2 = b.yields();
  return t1 != t2 && similar(types, t1, t2) && qualConv(types, mut.ptr(false, t1), mut.ptr(true, t2));
}
// /3.2.6: references to T1 and T2, not the same type, with T2 reference-compatible with T1.
inline bool refRule(const Types& types, Types& mut, const Scs& a, const Scs& b) {
  if (!a.hasRef || !b.hasRef || (a.ref.c == b.ref.c && a.ref.ty == b.ref.ty)) return false;
  return qualConv(types, mut.ptr(a.ref.c, a.ref.ty), mut.ptr(b.ref.c, b.ref.ty));
}
// /3.2.7: different source types, only for conversion functions, which the subset has none of.
inline bool sourceRule(const Scs&, const Scs&) { return false; }

inline bool rule(Types& types, u32 k, const Scs& a, const Scs& b) {
  switch (k) {
    case 0: return properSub(a, b);
    case 1: return rankRule(a, b);
    case 2: return rvalueRule(a, b);
    case 3: return functionRule(types, a, b);
    case 4: return qualRule(types, types, a, b);
    case 5: return refRule(types, types, a, b);
    default: return sourceRule(a, b);
  }
}
// The first rule that favours one of the two decides ("or, if not that").
inline bool ladder(Types& types, const Scs& a, const Scs& b) {
  for (u32 k = 0; k < 7; k++) {
    bool ab = rule(types, k, a, b), ba = rule(types, k, b, a);
    if (ab) return !ba;
    if (ba) return false;
  }
  return false;
}

// The comparison of two conversion sequences ([over.ics.rank]/1).
enum class Order : u8 { Better, Worse, Same };
inline Order order(bool better, bool worse) {
  return better && !worse ? Order::Better : worse && !better ? Order::Worse : Order::Same;
}
// [over.ics.rank]/3.2; that of the implicit object parameter of a static member function is neither
// better nor worse than any other ([over.best.ics.general]/8).
inline Order compareScs(Types& types, const Scs& a, const Scs& b) {
  if (a.anyObject || b.anyObject) return Order::Same;
  return order(ladder(types, a, b), ladder(types, b, a));
}
// [over.ics.rank]: /2.1 standard beats user-defined; /3.3 two user-defined ones with the same
// constructor or aggregate initialization of the same class compare by their second standard
// conversion sequences; otherwise sequences of the same form are indistinguishable. The ambiguous
// conversion sequence ranks as a user-defined sequence indistinguishable from any other
// ([over.best.ics.general]/12).
inline Order compare(Types& types, const Ics& a, const Ics& b) {
  if (a.user == User::None && b.user == User::None) return compareScs(types, a.s, b.s);
  if (a.user == User::None) return Order::Better;
  if (b.user == User::None) return Order::Worse;
  if (a.user == User::Ambiguous || b.user == User::Ambiguous) return Order::Same;
  if (a.user == b.user && a.cls == b.cls && (a.user == User::Aggregate || a.idx == b.idx)) return compareScs(types, a.s, b.s);
  return Order::Same;
}

// [over.match.best.general]/2 for two viable functions with `n` arguments; the other tie-breakers
// never apply to the functions the subset can declare (see Overload.lean).
inline bool betterFunction(Types& types, const Ics* f1, const Ics* f2, u32 n) {
  bool some = false;
  for (u32 i = 0; i < n; i++) {
    Order o = compare(types, f1[i], f2[i]);
    if (o == Order::Worse) return false;
    some |= o == Order::Better;
  }
  return some;
}

// No argument's implicit conversion sequence of `f1` is worse than that of `f2` (Overload.notWorse).
inline bool notWorse(Types& types, const Ics* f1, const Ics* f2, u32 n) {
  for (u32 i = 0; i < n; i++)
    if (compare(types, f1[i], f2[i]) == Order::Worse) return false;
  return true;
}

// A candidate constructor's class for the tie-breaker of [over.match.best.general]/2 between constructors
// (Overload.CtorOrigin): the class whose constructor it is, the classes it derives from (`basesFrom`, `basesN`
// in the caller's pool), its height in the graph of base classes, and its parameter types (`paramsFrom`,
// `paramsN`); `none` for a candidate that has none.
struct CtorOrigin {
  bool some = false;
  lookup::ClassId cls{};
  const lookup::ClassId* bases = nullptr;
  u32 basesN = 0;
  u32 height = 0;
  const TypeId* params = nullptr;
  u32 paramsN = 0;
};
// [over.match.best.general]/2: "F1 is a constructor for a class D, F2 is a constructor for a base class B of D,
// and for all arguments the corresponding parameters of F1 and F2 have the same type" (Overload.ctorTie).
inline bool ctorTie(const CtorOrigin& a, const CtorOrigin& b) {
  if (!(b.height < a.height) || a.paramsN != b.paramsN) return false;
  bool base = false;
  for (u32 i = 0; i < a.basesN && !base; i++) base = a.bases[i] == b.cls;
  if (!base) return false;
  for (u32 i = 0; i < a.paramsN; i++)
    if (a.params[i] != b.params[i]) return false;
  return true;
}
// [over.match.best.general]/2 for two viable constructors: by the conversion sequences, or, if not that, by
// the tie-breaker between a constructor of a class and one of its base class (Overload.betterCtor).
inline bool betterCtor(Types& types, const Ics* f1, const CtorOrigin& o1, const Ics* f2, const CtorOrigin& o2, u32 n) {
  if (betterFunction(types, f1, f2, n)) return true;
  return notWorse(types, f1, f2, n) && o1.some && o2.some && ctorTie(o1, o2);
}

// What [over.match.oper]/3 makes a candidate of an operator expression (Overload.Rewrite): a rewritten
// candidate, and whether it is a synthesized candidate with the order of its two parameters reversed.
struct Rewrite {
  bool rewritten = false;
  bool reversed = false;
};
// [over.match.best.general]/2's tie-breakers between candidates of an operator expression
// (Overload.rewriteTie): `F2` is a rewritten candidate and `F1` is not, or, if not that, both are and `F2`
// is a synthesized candidate with reversed order of parameters and `F1` is not.
inline bool rewriteTie(Rewrite a, Rewrite b) {
  return (b.rewritten && !a.rewritten) || (a.rewritten && b.rewritten && b.reversed && !a.reversed);
}
// [over.match.best.general]/2 for two viable candidates of an operator expression (Overload.betterOperator):
// better by the conversion sequences of the operands, or, if none is worse either way, by the tie-breakers
// of rewritten candidates.
inline bool betterOperator(Types& types, const Ics* f1, Rewrite r1, const Ics* f2, Rewrite r2, u32 n) {
  if (betterFunction(types, f1, f2, n)) return true;
  return notWorse(types, f1, f2, n) && rewriteTie(r1, r2);
}

// [over.match.best.general]/3, footnote: a tournament, then a verification pass; never by sorting.
// The index of the candidate better than every other one, or NONE. Mirrors Overload.best.
template <class Gt>
u32 best(u32 n, Gt gt) {
  if (n == 0) return NONE;
  u32 w = 0;
  for (u32 i = 1; i < n; i++)
    if (gt(i, w)) w = i;
  for (u32 i = 0; i < n; i++)
    if (i != w && !gt(w, i)) return NONE;
  return w;
}

}  // namespace lang::overload
