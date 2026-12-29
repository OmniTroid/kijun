// expect: exit 0
// [expr.const.core]/2: floating-point arithmetic in a constant evaluation, each operation's result checked by the
// arithmetic bullet (finite operands, finite result), in the machine's software floating point (S52)
constexpr double h(double x) { return x / 2 + 0.25; }
static_assert(h(1.0) == 0.75);
constexpr double sum(int n) { double s = 0; for (int i = 1; i <= n; ++i) s += 1.0 / i; return s; }
static_assert(sum(4) > 2.08 && sum(4) < 2.09);
constexpr double d = h(3.0);
static_assert(d == 1.75);
int main() { return d == 1.75 ? 0 : 1; }
