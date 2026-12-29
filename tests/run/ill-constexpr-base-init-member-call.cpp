// expect: ill-formed
// [class.base.init]/18, [expr.const.core]/2: a member function of the base class A called for the object under
// construction in the mem-initializer for A, before it has completed: undefined, so not a core constant expression
struct A { int v; constexpr A(int x) : v(x) {} constexpr int f() const { return v; } };
struct B : A { constexpr B() : A(f()) {} };
constexpr int g() { B b; return b.v; }
static_assert(g() == 0);
int main() { return 0; }
