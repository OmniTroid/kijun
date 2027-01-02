// expect: exit 0
// [expr.dynamic.cast]/2: a cast to an rvalue reference type of a glvalue of a complete class type, an xvalue (S90;
// before, not in the reference yet)
#include <typeinfo>
struct A { virtual ~A() {} };
struct B : A { };
int main() { B b; A& a = b; B&& r = dynamic_cast<B&&>(a); (void)r; return 0; }
