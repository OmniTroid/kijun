// expect: ill-formed
// [expr.const.core]/2, [expr.pre]/4: signed overflow
constexpr int x = 2147483647 + 1;
int main() { return x; }
