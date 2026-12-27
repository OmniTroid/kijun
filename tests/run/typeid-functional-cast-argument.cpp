// expect: exit 0
// [dcl.ambig.res]/2: `X(M(1))` could be no type-id ([dcl.fct]/1: `M(1)` is no parameter-declaration), so typeid's
// operand is the expression, a prvalue of type X (before S47 it stopped as a function type)
#include <typeinfo>
struct M { int v; M(int x) : v(x) {} };
struct X { int a; X(M m) : a(m.v) {} };
int main() { return typeid(X(M(1))) == typeid(X) ? 0 : 1; }
