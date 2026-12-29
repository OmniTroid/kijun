// expect: ill-formed
// [expr.const.core]/2, [expr.shift]/1: a shift by more than the width, in a static_assert-declaration (S52)
constexpr int s(int x) { return 1 << x; }
static_assert(s(40) == 0);
int main() { return 0; }
