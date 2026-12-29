// expect: not in the reference yet
// [expr.const.core]/2: a local of a polymorphic class created within the evaluation, whose implicitly defined default
// constructor records its dynamic type (slice 3 of the constant evaluation of calls, CLAUDE.md "Next"; S53 stops)
struct A { virtual constexpr int v() const { return 1; } int k = 2; };
constexpr int f() { A a; return a.k; }
static_assert(f() == 2);
int main() { return 0; }
