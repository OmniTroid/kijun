// expect: exit 5
// [expr.const.core]/9: a non-virtual member function called on an object of a polymorphic class not usable in constant
// expressions, whose lifetime includes the evaluation, that reads nothing of it (S56)
struct A { constexpr virtual int f() const { return 1; } int k = 3; constexpr int g() const { return 5; } };
struct B : A { constexpr int f() const override { return 2; } };
B d;
constexpr int nv(const A& a) { return a.g(); }
static_assert(nv(d) == 5);
int main() { return nv(d); }
