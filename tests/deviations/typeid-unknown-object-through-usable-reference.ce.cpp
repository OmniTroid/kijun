// [I] MODEL.md 9.2 (S50), [expr.const.core]/2, /9: `rb`, a constexpr reference, is usable in constant expressions, but
// the object it refers to, `d`, is not; the subset reads d's dynamic type as constexpr-unknown, so typeid(rb) is not a
// constant expression (candidate Core issue: /9 makes constexpr-unknown the dynamic type of the objects id-expressions
// refer to only). The reference stops on it. Clang accepts it; GCC rejects it.
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
D d;
constexpr B& rb = d;
constexpr const std::type_info& r = typeid(rb);
int main() { return 0; }
