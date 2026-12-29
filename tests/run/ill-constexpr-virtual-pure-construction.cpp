// expect: ill-formed
// [class.abstract]/6, [expr.const.core]/2: a virtual call of a pure virtual function from a constructor of an abstract
// class, in a constant evaluation: undefined, so not a core constant expression
struct A { constexpr virtual int f() const = 0; int k; constexpr A() : k(f()) {} };
struct B : A { constexpr int f() const override { return 1; } constexpr B() {} };
constexpr int g() { B b; return b.k; }
static_assert(g() == 1);
int main() { return 0; }
