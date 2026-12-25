// expect: ill-formed
// [expr.bit.and]/1: integral operands
int main() { double d = 3; return d & 1; }
