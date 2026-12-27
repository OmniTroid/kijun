// expect: ill-formed
// [expr.unary.general]/1, [expr.alignof]/1: the operand of alignof is a nofun-type-id, never an expression
int main() { int a = 1; return alignof(a) == alignof(int) ? 0 : 1; }
