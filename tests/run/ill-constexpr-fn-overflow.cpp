// expect: ill-formed
// [expr.const.core]/2, [expr.pre]/4: signed integer overflow, in a case label (S52)
constexpr int o(int x) { return x + 1; }
int main() { switch (0) { case o(2147483647): return 1; } return 0; }
