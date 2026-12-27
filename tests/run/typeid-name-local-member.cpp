// expect: exit 0
// [class.local]/1, [type.info]/8, [expr.typeid]/6: name() of local classes of member functions, the
// encoding a nested name with the function's cv- and ref-qualifiers (N [K] [R|O] <prefix> <name> E),
// static member functions, ones defined outside the class, of a nested class, of a class of a named and
// of an unnamed namespace (no L for a member function), and operator= (the <operator-name> aS)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S {
  int a;
  void m() { struct A {}; out(typeid(A).name()); }
  void c() const { struct A {}; out(typeid(A).name()); }
  void l() & { struct A {}; out(typeid(A).name()); }
  void r() && { struct A {}; out(typeid(A).name()); }
  void cl() const & { struct A {}; out(typeid(A).name()); }
  static void s(int) { struct A {}; out(typeid(A).name()); out(typeid(S A::*).name()); }
  void o(S*);
  S& operator=(const S&) { struct A {}; out(typeid(A).name()); return *this; }
  struct In { void g() { struct A {}; out(typeid(A).name()); }
              void h(In*) { struct A {}; out(typeid(A).name()); out(typeid(In* A::*).name()); } };
};
void S::o(S*) { struct A {}; out(typeid(A).name()); out(typeid(S* A::*).name()); }
namespace N { struct T { void g() const { struct A {}; out(typeid(A).name()); } }; }
namespace { struct Y { void g() { struct A {}; out(typeid(A).name()); } static void h() { struct A {}; out(typeid(A).name()); } }; }
int main() {
  S s{}; s.m(); s.c(); s.l(); S().r(); s.cl(); S::s(0); s.o(0); s = s; S::In().g(); S::In().h(0);
  N::T().g(); Y().g(); Y::h();
  return 0;
}
