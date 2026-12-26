// expect: undefined
// [class.base.init]/18: a dynamic_cast performed in a ctor-initializer before the mem-initializers for
// base classes have completed (A's has, B's has not)
#include <typeinfo>
struct A { virtual ~A() {} };
struct B { B(int) {} };
struct C : A, B { C() : A(), B((dynamic_cast<C&>(static_cast<A&>(*this)), 0)) {} };
int main() { C c; return 0; }
