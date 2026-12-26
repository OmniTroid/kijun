// expect: not in the reference yet
// [expr.typeid]/6, [dcl.ambig.res]/2: a type-id of a function type with parameters is not in the reference yet
#include <typeinfo>
int main() { return typeid(void(int)) == typeid(void(int)) ? 0 : 1; }
