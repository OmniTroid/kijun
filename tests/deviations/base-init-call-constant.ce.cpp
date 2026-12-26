// [class.base.init]/18, [expr.const.core]/2: in B's constructor, `A(f())` calls B::f for the B under construction
// before the mem-initializer for its base class A has completed: not a constant expression
struct A { int v; constexpr A(int x) : v(x) {} };
struct B : A { constexpr int f() const { return 1; } constexpr B() : A(f()) {} };
constexpr B b;
int main() { return b.v; }
