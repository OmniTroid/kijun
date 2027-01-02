// expect: exit 12
// [expr.dynamic.cast]/2, /9, /10 (S90): dynamic_cast to an rvalue reference type of a glvalue (an lvalue, an xvalue, a class
// prvalue materialized by [basic.lval]/7), an xvalue; a failed one throws std::bad_cast
#include <typeinfo>
struct A { virtual ~A() {} };
struct B : A { int v = 5; };
int main() {
  B b;
  A& a = b;
  B&& r = dynamic_cast<B&&>(a);
  B&& s = dynamic_cast<B&&>(static_cast<A&&>(a));
  A&& t = dynamic_cast<A&&>(B{});
  (void)t;
  A x;
  try { B&& y = dynamic_cast<B&&>(x); (void)y; } catch (std::bad_cast&) { return r.v + s.v + 2; }
  return 0;
}
