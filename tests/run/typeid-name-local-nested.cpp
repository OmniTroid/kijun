// expect: exit 0
// [class.local]/1: a nested class of a local class is a local class; [type.info]/8, [expr.typeid]/6: its
// name a nested name within the <local-name> (Z <encoding> E N <prefix> <name> E), as are member
// enumerations; a local class of a member function of a local class has that function's <local-name> as
// its encoding, recursively; local classes of nested blocks, of for, if and switch statements and of a
// handler are named as those of the function's outermost block; a local class's operator= (aS) and a member
// function with a parameter of a local enumeration, substituted
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { int a; };
void nest() { struct A { struct B { enum E { e }; }; enum F { f }; enum class G { g }; };
  out(typeid(A::B).name()); out(typeid(A::F).name()); out(typeid(A::G).name()); out(typeid(A::B::E).name());
  out(typeid(A::B*).name()); out(typeid(A::B A::*).name()); out(typeid(A::B A::B::*).name()); }
void lm(S*) { struct A { void g(A*) { struct B {}; out(typeid(B).name()); out(typeid(B A::*).name()); out(typeid(A B::*).name());
                                      out(typeid(S B::*).name()); }
                         static void h(int) { struct B {}; out(typeid(B).name()); }
                         void c() const & { struct B {}; out(typeid(B).name()); }
                         struct In { void k() { struct B {}; out(typeid(B).name()); } }; };
  A().g(0); A::h(0); A a; a.c(); A::In().k(); }
void blk(int x) { { struct A {}; out(typeid(A).name()); } for (int i = 0; i < 1; ++i) { struct B {}; out(typeid(B).name()); }
  if (x) { struct C {}; out(typeid(C).name()); } switch (x) { case 1: { struct D {}; out(typeid(D).name()); } }
  try { throw 1; } catch (int) { struct E {}; out(typeid(E).name()); } }
void la() { enum E { e }; struct A { A& operator=(const A&) { struct B {}; out(typeid(B).name()); return *this; }
                                     void g(E, A*) { struct C {}; out(typeid(C).name()); out(typeid(E C::*).name()); } };
  A a, b; a = b; a.g(e, 0); }
int main() { nest(); lm(0); blk(1); la(); return 0; }
