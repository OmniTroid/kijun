// expect: undefined
// [basic.life]/8: a glvalue referring to an object whose lifetime ended "used as the operand of a dynamic_cast", to a
// reference to its own class ([expr.dynamic.cast]/3; S75)
#include <new>
struct B { virtual ~B() {} };
int main() {
  B d;
  B* p = &d;
  p->~B();
  B& q = dynamic_cast<B&>(*p);
  new (&d) B;
  return &q == &d ? 0 : 1;
}
