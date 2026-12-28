// [I] MODEL.md 9.2 (S50), [expr.const.core]/2, /9, [expr.const.init]/7: `rb`, a reference constant-initialized, is usable
// in constant expressions; the object it refers to is not, and typeid(rb) depends on its dynamic type (S50). Clang accepts
// it; GCC rejects it.
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
D d;
B& rb = d;
constexpr const std::type_info& r = typeid(rb);
int main() { return 0; }
