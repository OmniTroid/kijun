// expect: ill-formed
// [expr.const.core]/2: a finite arithmetic operation whose result is not finite
constexpr double d = 1.0 / 0.0;
int main() { return 0; }
