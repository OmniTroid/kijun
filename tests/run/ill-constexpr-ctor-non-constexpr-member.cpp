// expect: ill-formed
// [class.default.ctor]/4, [expr.const.core]/2: the implicitly defined default constructor is constexpr, but it invokes
// the member's constructor, not declared constexpr
struct M { int v; M() : v(1) {} };
struct S { M m; };
constexpr int f() { S s; return s.m.v; }
static_assert(f() == 1);
int main() { return 0; }
