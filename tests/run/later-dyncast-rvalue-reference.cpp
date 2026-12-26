// expect: not in the reference yet
// [expr.dynamic.cast]/2: a cast to an rvalue reference type; rvalue references are outside the subset
#include <typeinfo>
struct A { virtual ~A() {} };
struct B : A { };
int main() { B b; A& a = b; B&& r = dynamic_cast<B&&>(a); (void)r; return 0; }
