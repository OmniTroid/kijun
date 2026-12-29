// expect: exit 6
// [expr.comma]/1, [expr.cond]/1, [expr.log.and]/2: comma, conditional and && in a constant evaluation (S52)
constexpr int f(int x) { int a = 0, b = 0; a = (b = x, b + 1); return a > 2 && b < 10 ? a : -1; }
static_assert(f(4) == 5 && f(1) == -1);
int main() { return f(5); }
