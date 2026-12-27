// expect: not in the reference yet
// [dcl.name]/1: `int(C::*)` is a type-id; before S47 called ill-formed ("expected a member name after '::'"), a bug
#include <typeinfo>
struct C { int m; };
int main() { return typeid(int(C::*)) == typeid(int C::*) ? 0 : 1; }
