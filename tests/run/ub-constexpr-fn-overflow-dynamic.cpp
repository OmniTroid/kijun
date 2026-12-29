// expect: undefined
// [expr.const.core]/2, [basic.start.static]/2, [expr.pre]/4: a call of a constexpr function whose evaluation overflows is
// not a constant expression; `x` is dynamically initialized, where the overflow is undefined (S52)
constexpr int o(int x) { return x + 1; }
int x = o(2147483647);
int main() { return 0; }
