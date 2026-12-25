// expect: ill-formed
// [expr.unary.op]/10: the operand of ~ shall have integral or unscoped enumeration type
int main() { return ~1.0; }
