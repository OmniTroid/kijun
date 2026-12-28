// expect: exit 15
// [basic.start.static]/2, [expr.typeid]/4: a reference or pointer with static storage duration initialized by typeid of
// a glvalue of a polymorphic class referring to a constexpr object, and a bool initialized by == on type_info objects, are
// constant-initialized, before any dynamic initialization (S50; before, dynamic initialization, a bug since S34)
#include <typeinfo>
struct B { virtual void g() const {} int b = 1; };
struct D : B { int x = 3; };
int f();
int y = f();
constexpr D d{};
constexpr const B* pb = &d;
const std::type_info& r = typeid(*pb);
const std::type_info* p = &typeid(d);
bool same = typeid(*pb) == typeid(D);
bool differ = typeid(*pb) != typeid(B);
int f() { return (&r == &typeid(D)) + 2 * (p == &typeid(D)) + 4 * same + 8 * differ; }
int main() { return y; }
