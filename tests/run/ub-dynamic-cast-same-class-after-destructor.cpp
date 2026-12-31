// expect: undefined
// [basic.life]/7: the pointer is used as the operand of a dynamic_cast after the lifetime of the object ended; the cast is
// to the operand's own class ([expr.dynamic.cast]/3), whose result is the operand, and still undefined (S75, TExpr.dynCheck;
// before S75 elaborated as the implicit conversion and never checked)
#include <new>
struct B { virtual ~B() {} };
int main() {
  B d;
  B* p = &d;
  p->~B();
  B* q = dynamic_cast<B*>(p);
  new (&d) B;
  return q ? 0 : 1;
}
