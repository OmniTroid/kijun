// expect: ill-formed
// [expr.dynamic.cast]/2: for an lvalue reference type, the operand is an lvalue of a complete class type
#include <typeinfo>
struct B { virtual ~B() {} };
int main() { int i = 0; dynamic_cast<B&>(i); return 0; }
