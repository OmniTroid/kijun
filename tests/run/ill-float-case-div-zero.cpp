// expect: ill-formed
// [expr.const.core]/2: division by zero is undefined ([expr.mul]/4), so not constant
int main() { switch (1) { case (int)(1.0 / 0.0 > 0): return 1; } return 0; }
