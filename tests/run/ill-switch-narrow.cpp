// expect: ill-formed
// [stmt.switch]/2 with [expr.const.const]: the conversion of a case constant must not narrow
int main() { switch (1) { case 0x100000000: return 1; } return 0; }
