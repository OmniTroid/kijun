// expect: exit 0
// [expr.typeid]/6, [dcl.ambig.res]/2 (S93; before, a stop): `typeid(void(int))`, a type-id of a function type with a
// parameter-declaration-clause
#include <typeinfo>
int main() { return typeid(void(int)) == typeid(void(int)) ? 0 : 1; }
