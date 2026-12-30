// expect: ill-formed
// [expr.new]/1: the allocated type shall not be an abstract class type ([class.abstract]/3)
#include <new>
struct A { virtual void f() = 0; };
struct B : A { void f() {} };
int main() { B b; new (&b) A; return 0; }
