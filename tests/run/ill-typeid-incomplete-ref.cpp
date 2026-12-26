// expect: ill-formed
// [expr.typeid]/2: a type-id of reference to a class not completely defined
#include <typeinfo>
struct X;
int main() { typeid(const X&); return 0; }
