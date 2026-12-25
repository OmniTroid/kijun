// expect: ill-formed
// [expr.const.core]/2: the truncated value does not fit int ([conv.fpint]/1)
int main() { switch (1) { case (int)1e10: return 1; } return 0; }
