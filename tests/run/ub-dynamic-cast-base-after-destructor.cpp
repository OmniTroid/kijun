// expect: undefined
// [basic.life]/7, [expr.dynamic.cast]/4, /7 (S75): a dynamic_cast to a base class ("equivalent to B* bp = dp;") of a pointer
// to an object whose lifetime an explicit destructor call ended, of a class with a trivial destructor, where [class.cdtor]/1
// does not apply
#include <new>
struct A { int a; };
struct B : A { int b; };
int main() {
  B d;
  B* p = &d;
  p->~B();
  A* q = dynamic_cast<A*>(p);
  new (&d) B;
  return q ? 0 : 1;
}
