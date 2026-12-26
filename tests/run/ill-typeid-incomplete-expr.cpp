// expect: ill-formed
// [expr.typeid]/2: the class of an expression operand is completely defined
#include <typeinfo>
struct X;
X& r();
int main() { typeid(r()); return 0; }
