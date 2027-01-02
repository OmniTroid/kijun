// expect: exit 1
// [expr.typeid]/6, [dcl.typedef]/2 (S93): `typeid(F)` for a typedef-name of a function type and `typeid(int(int))` name
// one `type_info` object
#include <typeinfo>
typedef int F(int);
int main() { return typeid(F) == typeid(int(int)); }
