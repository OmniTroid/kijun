// expect: not in the reference yet
// [expr.const.core]/2: a local initialized by a user-provided constexpr constructor (slice 3; S53 stops)
struct S { int v; constexpr S(int x) : v(x + 1) {} };
constexpr int f() { S s(1); return s.v; }
static_assert(f() == 2);
int main() { return 0; }
