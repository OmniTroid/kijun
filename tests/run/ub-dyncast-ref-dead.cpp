// expect: undefined
// [expr.dynamic.cast]/7, [basic.life]/8: the operand refers to an object whose lifetime has ended
#include <typeinfo>
struct A { virtual ~A() {} };
struct B : A { };
A* p;
void f() { A a; p = &a; }
int main() { f(); dynamic_cast<B&>(*p); return 0; }
