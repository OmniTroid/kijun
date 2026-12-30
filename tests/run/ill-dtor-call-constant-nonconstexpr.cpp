// expect: ill-formed
// [expr.const.core]/2 (S61): an explicit call of a destructor that is not constexpr invokes a non-constexpr function
struct S { int v = 1; constexpr S() {} ~S() {} };
union U { S s; int i; constexpr U() : s() {} constexpr ~U() {} };
constexpr int f() { U u; u.s.~S(); u.i = 3; return u.i; }
static_assert(f() == 3);
int main() { return 0; }
