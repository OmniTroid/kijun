// expect: exit 0
// [expr.typeid]/6, [type.info]: typeid of a type-id and name() of its type_info object, a null-terminated string
#include <typeinfo>
int main() { return typeid(int).name() != nullptr ? 0 : 1; }
