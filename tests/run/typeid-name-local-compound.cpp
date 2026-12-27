// expect: exit 0
// [class.local]/1, [type.info]/8, [expr.typeid]/6, /7: name() of pointers, references (the referenced
// type), const and pointers to members of local classes, with the substitutions (Itanium 5.1.10): the
// candidates of the function's encoding, its parameter types, come before the local class's, and a later
// part of the type substitutes them; a second <local-name> of one function substitutes its parameters
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { int a; };
namespace N { struct T {}; }
void f2(S, S*, S&, const S*) { struct A {}; out(typeid(A).name()); out(typeid(A*).name()); out(typeid(S* A::*).name());
  out(typeid(A A::*).name()); out(typeid(const A&).name()); out(typeid(const A* const*).name()); }
void f4(N::T, N::T*) { struct A {}; out(typeid(N::T A::*).name()); out(typeid(N::T* A::*).name()); }
void f6(const S*, const S*) { struct A {}; out(typeid(const S* A::*).name()); out(typeid(const S A::*).name()); }
void f7(S, S*) { struct A { struct B {}; }; out(typeid(A::B A::*).name()); out(typeid(A::B).name()); out(typeid(A::B*).name()); }
int main() { struct A {}; out(typeid(A).name()); out(typeid(A*).name()); out(typeid(const A*).name()); out(typeid(A&).name());
  out(typeid(int A::*).name()); out(typeid(A A::*).name()); out(typeid(const A A::*).name());
  S s{}; f2(s, 0, s, 0); f4(N::T(), 0); f6(0, 0); f7(s, 0); return 0; }
