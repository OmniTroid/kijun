// expect: exit 6
// [expr.const.core]/2, [class.dtor]/16, [class.union.general]/5 (S61): constexpr functions that destroy a variant member
// explicitly and make another member active, in static_assert, an enumerator and a constexpr variable; the objects' lifetimes
// began within the evaluation
struct S { int v; constexpr S() : v(1) {} constexpr ~S() {} };
union U { S s; int i; constexpr U() : s() {} constexpr ~U() {} };
constexpr int f() { U u; u.s.~S(); u.i = 3; return u.i; }
enum E { e = f() };
constexpr int c = f();
static_assert(f() == 3);
int main() { return e + c; }
