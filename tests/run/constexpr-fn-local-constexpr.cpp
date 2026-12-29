// expect: exit 6
// [dcl.constexpr]/6, [expr.const.core]/2: constexpr and const locals of a constexpr function, one initialized by a call of
// another, its initializer evaluated where the function is defined; parameters modified by compound assignment (S52)
constexpr int g(int a) { return a + 1; }
constexpr int f(int x) { constexpr int k = g(1); const int j = 3; x *= k; x += j; return x; }
static_assert(f(4) == 11);
constexpr int m(int x) { x += 5; x *= 2; return x; }
static_assert(m(1) == 12);
int main() { return f(1) + m(-4) - 1; }
