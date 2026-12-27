// expect: ill-formed
// [expr.const.core]/2: the class temporary's initialization invokes a user-provided constructor, not constexpr
struct S { int v; S(int x) : v(x) {} };
static_assert(S{1}.v == 1);
int main() { return 0; }
