// expect: ill-formed
// [expr.dynamic.cast]/2: an xvalue is not an lvalue ([expr.mptr.oper]/6: B().*p of a prvalue is an xvalue)
#include <typeinfo>
struct A { virtual ~A() {} };
struct B { A a; };
A B::* p = &B::a;
int main() { dynamic_cast<A&>(B().*p); return 0; }
