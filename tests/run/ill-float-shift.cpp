// expect: ill-formed
// [expr.shift]/1: integral operands
int main() { return 1 << 1.0; }
