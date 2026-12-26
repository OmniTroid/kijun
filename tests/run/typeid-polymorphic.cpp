// expect: exit 0
// [expr.typeid]/4: a glvalue of a polymorphic class type gives the type of the most derived object, through
// a base class reference, `*p`, a virtual base class and a call returning a reference; /5: otherwise the
// static type, for a glvalue of a class that is not polymorphic, a prvalue and a pointer
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} }; struct B : A {}; struct C : B {};
struct N { }; struct M : N {};
struct V { virtual void f() {} }; struct W : virtual V {}; struct X : W {};
C c;
A& ra() { return c; }
int main() {
  B b; A& a = b; A* p = &b; X x; V& v = x; W& w = x; M m; N& n = m;
  out(typeid(a).name()); out(typeid(*p).name()); out(typeid((*p)).name()); out(typeid(v).name()); out(typeid(w).name());
  out(typeid(ra()).name()); out(typeid(n).name()); out(typeid(A()).name()); out(typeid(B{}).name()); out(typeid(p).name());
  out(typeid(&a).name()); out(typeid(c).name());
  const A& ca = c;
  return typeid(ca) == typeid(C) && typeid(a) != typeid(A) && typeid(*p) == typeid(b) ? 0 : 1;
}
