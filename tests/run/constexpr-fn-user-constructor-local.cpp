// expect: exit 2
// [dcl.constexpr]/4, [expr.const.core]/2: a local initialized by a user-provided constexpr constructor, its
// mem-initializer evaluated in the constant evaluation (S55; S53 stopped at the constructor, slice 3)
struct S { int v; constexpr S(int x) : v(x + 1) {} };
constexpr int f() { S s(1); return s.v; }
static_assert(f() == 2);
int main() { return f(); }
