// expect: ill-formed
// [expr.const.core]/9: a reference that is not usable in constant expressions is treated as binding to an unspecified
// object whose dynamic type is constexpr-unknown, so typeid of it in a static_assert-declaration is not a constant
// expression (/2; /9's example `typeid(trident)`) (S50; before, not in the reference yet)
#include <typeinfo>
struct B { virtual void g() const {} };
void h(B& br) { static_assert(typeid(br) == typeid(B)); }
int main() { return 0; }
