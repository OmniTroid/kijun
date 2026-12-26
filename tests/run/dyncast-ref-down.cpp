// expect: exit 0
// [expr.dynamic.cast]/2: the result of a cast to an lvalue reference is an lvalue of the class; /9, the
// first step: a downcast to the object the operand is a public base class subobject of; /1: a cast that
// adds const
#include <typeinfo>
struct A { virtual ~A() {} int a = 1; };
struct B : A { int b = 2; };
int main() {
  B b;
  A& ra = b;
  B& rb = dynamic_cast<B&>(ra);
  rb.b = 5;
  const A& ca = b;
  const B& cb = dynamic_cast<const B&>(ca);
  const B& cc = dynamic_cast<const B&>(ra);
  return &rb == &b && &cb == &b && &cc == &b && b.b == 5 ? 0 : 1;
}
