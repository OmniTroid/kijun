// expect: ill-formed
// [expr.const.core]/2, [basic.life]/8 (S75): a dynamic_cast to a reference to a base class ([expr.dynamic.cast]/4) of a glvalue
// referring to an object whose lifetime ended within the evaluation
#include <new>
struct A { int a; };
struct B : A { int b; };
constexpr bool f() { B b{{1}, 2}; b.~B(); A& r = dynamic_cast<A&>(b); new (&b) B{{3}, 4}; return &r == &b; }
static_assert(f());
int main() { return 0; }
