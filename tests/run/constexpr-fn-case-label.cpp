// expect: exit 2
// [stmt.label]/2, [expr.const.core]/2: case labels calling constexpr functions (S52)
constexpr int f(int k) { return 10 * k; }
int pick(int v) { switch (v) { case f(1): return 1; case f(2): return 2; default: return 0; } }
int main() { return pick(20) + pick(30); }
