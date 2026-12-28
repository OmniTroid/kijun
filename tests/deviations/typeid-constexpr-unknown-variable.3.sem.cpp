// expect: exit 0
// [expr.const.core]/2, /9, [basic.start.static]/2: typeid of a variable not usable in constant expressions is not a
// constant expression, so `p` is initialized dynamically, after `y = f()` read it (null) (S50); Clang and GCC initialize it
// statically, following /9's example (`typeid(dc)`)
#include <typeinfo>
struct B { virtual void g() const {} };
struct D : B { };
int f();
int y = f();
D d;
const std::type_info* p = &typeid(d);
int f() { return p != nullptr; }
int main() { return y; }
