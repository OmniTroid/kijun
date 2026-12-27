// expect: exit 12
// [expr.const.core]/2, [dcl.constexpr]/6, [expr.const.init]/6: constexpr variables and const integer variables
// initialized from members of class temporaries are usable in constant expressions
struct S { int v; int w; };
struct M { int a; int b; };
struct N { M m; int c; };
constexpr int x = S{5, 6}.w;
const int n = S{3}.v;
constexpr M m = N{{1, 2}, 3}.m;
static_assert(x == 6 && n == 3 && m.b == 2);
int main() { return x + n + m.a + m.b + (N{{1, 2}, 3}.c - 3); }
