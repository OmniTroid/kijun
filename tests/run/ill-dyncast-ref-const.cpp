// expect: ill-formed
// [expr.dynamic.cast]/1: the cast casts away constness ([expr.const.cast]/6)
#include <typeinfo>
struct A { virtual ~A() {} };
struct B : A { };
int main() { B b; const A& a = b; dynamic_cast<B&>(a); return 0; }
