// expect: ill-formed
// [expr.const.core]/2, /9: `d` is not usable in constant expressions, so its dynamic type is constexpr-unknown, and
// typeid on a glvalue that refers to it is not a core constant expression (S50; candidate Core issue: /9's example accepts
// `typeid(dc)` for an `extern Swim dc;`, "can only be typeid(Swim)"). Clang and GCC follow the example.
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
D d;
constexpr const std::type_info& r = typeid(d);
int main() { return r == typeid(D) ? 0 : 1; }
