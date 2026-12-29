// expect: exit 11
// [dcl.fct.default]/1, [expr.const.core]/2: a default argument reading a constexpr variable, in a constant evaluation
// (S52)
constexpr int k = 4;
constexpr int f(int a, int b = k * 2) { return a + b; }
static_assert(f(1) == 9 && f(1, 1) == 2);
int main() { return f(3); }
