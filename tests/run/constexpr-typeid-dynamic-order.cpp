// expect: exit 0
// [I] MODEL.md 9.2 (S50), [expr.const.core]/9: typeid of a glvalue reached through a pointer to an object that is not
// usable in constant expressions depends on a dynamic type the subset reads as constexpr-unknown, so these variables are
// initialized dynamically, in order; `y = f()` reads them before that
#include <typeinfo>
struct B { virtual void g() const {} int b = 1; };
struct D : B { int x = 3; };
int f();
int y = f();
D d;
B* pb = &d;
const std::type_info* p = &typeid(*pb);
bool same = typeid(*pb) == typeid(D);
int f() { return (p != nullptr) + 2 * same; }
int main() { return y; }
