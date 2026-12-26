// expect: exit 0
// [expr.dynamic.cast]/9: the run-time check fails for an ambiguous target (two C objects in the most
// derived object) and for a non-public base class subobject, which are not ill-formed: neither is /4's
// conversion ([expr.dynamic.cast]/10's example: D& dr = dynamic_cast<D&>(*bp) fails)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
class A { virtual void f() {} };
class B { virtual void g() {} };
class D : public virtual A, private B { };
class E : public D, public B { };
class F : public E, public D { };
struct P { virtual ~P() {} };
struct Q : private P { P& self() { return *this; } };
int main() {
  D d;
  B* bp = (B*)&d;
  try { D& dr = dynamic_cast<D&>(*bp); (void)dr; out("no"); } catch (std::bad_cast&) { out("private base fails"); }
  F f;
  A& a = f;
  try { D& dd = dynamic_cast<D&>(a); (void)dd; out("no"); } catch (std::bad_cast&) { out("two D fail"); }
  E& e = dynamic_cast<E&>(a);
  out(&e == static_cast<E*>(&f) ? "unique E" : "bad");
  Q q;
  try { dynamic_cast<Q&>(q.self()); out("no"); } catch (std::bad_cast&) { out("private downcast fails"); }
  return 0;
}
