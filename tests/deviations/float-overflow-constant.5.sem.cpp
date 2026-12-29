// expect: ill-formed
// [expr.const.core]/2: an arithmetic expression whose operands are finite and whose result is not, in the body of a
// constexpr function a static_assert-declaration calls (S52; Clang accepts it)
constexpr double h(double x) { return x * 1e308; }
static_assert(h(10.0) > 0);
int main() { return 0; }
