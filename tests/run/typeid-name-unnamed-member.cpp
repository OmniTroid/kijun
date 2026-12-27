// expect: exit 0
// [class.mem.general], [type.info]/8, [expr.typeid]/6: name() of unnamed classes, unions and enumerations
// that are members of a class, the Itanium <unnamed-type-name> Ut [<n-2>] _ (5.1.5.5), numbered in
// lexical order among the unnamed classes and enumerations of their class, anonymous unions counted, as
// Clang and GCC count them (MODEL.md 14), each class its own numbering (a member class's unnamed
// members, and one defined in an unnamed class); without a declarator too, of a class of a namespace, as
// prefixes and in pointers and pointers to members, of a member class defined outside its class and of a
// class of an inline namespace
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { struct { int a; } m; enum { e } k; union { int u; }; struct { int b; } n; enum { e2 } k2; };
struct T { struct In { struct { int a; } x; }; struct { int c; } y; };
struct U { struct { int a; } p; union { int u1; }; union { int u2; } q; };
struct V { enum { f0 } a; struct W { struct { int z; } w; } b; struct { int c; } c; };
struct R { enum : int { r0 } a; enum : long { r1 }; struct { struct In {} i; enum { ie } j; } m; struct { int q; } *p; };
namespace N { struct X { struct { int a; } m; }; }
struct Q { struct In; };
struct Q::In { struct { int a; } m; enum { x } k; };
namespace M { inline namespace I { struct T { struct { int z; } m; }; } }
int main() {
  S s{}; out(typeid(s.m).name()); out(typeid(s.k).name()); out(typeid(s.n).name()); out(typeid(s.k2).name()); out(typeid(S::e).name());
  out(typeid(&s.m).name()); out(typeid(&S::m).name()); out(typeid(&s.n.b).name());
  T t{}; out(typeid(t.y).name()); out(typeid(T::In().x).name()); U u{}; out(typeid(u.p).name()); out(typeid(u.q).name());
  V v{}; out(typeid(v.a).name()); out(typeid(v.b.w).name()); out(typeid(v.c).name());
  R r{}; out(typeid(r.a).name()); out(typeid(R::r1).name()); out(typeid(r.m.i).name()); out(typeid(r.m.j).name()); out(typeid(r.p).name());
  N::X x{}; out(typeid(x.m).name()); out(typeid(&N::X::m).name());
  Q::In i{}; out(typeid(i.m).name()); out(typeid(i.k).name()); M::T mt{}; out(typeid(mt.m).name());
  return 0;
}
