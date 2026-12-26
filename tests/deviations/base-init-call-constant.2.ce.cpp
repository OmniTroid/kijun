// [class.base.init]/18, its example's second half: in D's constructor, `C(f())` calls B::f for the D under
// construction before the mem-initializer for its base class C has completed: not a constant expression
struct A { constexpr A(int) {} };
struct B : A { int j; constexpr int f() { return 3; } constexpr B() : A(0), j(f()) {} };
struct C { constexpr C(int) {} };
struct D : B, C { int i; constexpr D() : C(f()), i(f()) {} };
constexpr D d;
int main() { return 0; }
