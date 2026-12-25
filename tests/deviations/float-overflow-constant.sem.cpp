// expect: ill-formed
// [expr.const.core]/2: finite operands, a result that is not finite
int main() { switch (1) { case (int)(1e308 * 10 > 0): return 1; } return 0; }
