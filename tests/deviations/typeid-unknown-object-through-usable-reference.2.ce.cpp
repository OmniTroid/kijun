// [I] MODEL.md 9.2 (S50), [expr.const.core]/2, /9: `pb`, a constexpr pointer, is usable in constant expressions, but the
// object it points to is not; typeid(*pb) depends on its dynamic type, which the subset reads as constexpr-unknown (S50).
// Clang accepts it; GCC rejects it.
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
D d;
constexpr B* pb = &d;
constexpr const std::type_info& r = typeid(*pb);
int main() { return 0; }
