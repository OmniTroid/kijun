// expect: ill-formed
// [expr.const.core]/2, /9: typeid of the glvalue `static_cast<B&>(d)`, which refers to the variable `d`, not usable in
// constant expressions, whose dynamic type is constexpr-unknown: not a core constant expression (S50). Clang accepts it.
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
D d;
constexpr const std::type_info& r = typeid(static_cast<B&>(d));
int main() { return 0; }
