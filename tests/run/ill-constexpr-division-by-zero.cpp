// expect: ill-formed
// [expr.const.core]/2, [expr.mul]/4: undefined behavior
constexpr int x = 1 / 0;
int main() { return x; }
