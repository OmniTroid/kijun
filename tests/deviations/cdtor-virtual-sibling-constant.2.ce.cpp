// [class.cdtor]/4, [expr.const.core]/2: B's constructor, run for D's base class subobject, calls a virtual function through
// a pointer to its sibling A, neither B nor a base of B: not a constant expression
struct A { constexpr virtual int f() const { return 1; } };
struct B { int r; constexpr B(A* a) : r(a->f()) {} };
struct D : A, B { constexpr int f() const override { return 2; } constexpr D() : B(this) {} };
constexpr int g() { D d; return d.r; }
static_assert(g() == 1);
int main() { return 0; }
