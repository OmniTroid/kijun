// expect: ill-formed
// [expr.mul]/2: the operands of % shall have integral or unscoped enumeration type
int main() { double d = 5; return d % 2; }
