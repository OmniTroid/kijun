// expect: exit 15
// [basic.start.static]/2, [expr.dynamic.cast]/8, /9: a variable with static storage duration initialized by a
// dynamic_cast of a pointer into a constexpr object is constant-initialized, before any dynamic initialization, so
// `y = f()` reads the results (S50; before, dynamic initialization, a bug since S22)
struct B { virtual void g() const {} int b = 1; };
struct C { virtual void h() const {} int c = 2; };
struct D : B, C { int x = 3; };
int f();
int y = f();
constexpr D d{};
constexpr const B* pb = &d;
const void* v = dynamic_cast<const void*>(pb);
const D* q = dynamic_cast<const D*>(pb);
const C* r = dynamic_cast<const C*>(pb);
void* w = dynamic_cast<void*>(const_cast<D*>(&d));
int f() { return (v == &d) + 2 * (q == &d) + 4 * (r == static_cast<const C*>(&d)) + 8 * (w == &d); }
int main() { return y; }
