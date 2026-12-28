// expect: ill-formed
// [expr.const.core]/2, /9: `d` is not usable in constant expressions, so its dynamic type is constexpr-unknown, and a
// dynamic_cast on a glvalue that refers to it is not a core constant expression (S50)
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
D d;
constexpr D& rd = dynamic_cast<D&>(static_cast<B&>(d));
int main() { return 0; }
