// expect: ill-formed
// [expr.typeid]/2: the class of a type-id is completely defined
#include <typeinfo>
struct X;
int main() { typeid(X); return 0; }
