// expect: ill-formed
// [expr.typeid]/2: in its member-specification outside a complete-class context the class is incomplete
#include <typeinfo>
struct X { static const int n = sizeof(typeid(X)); };
int main() { return 0; }
