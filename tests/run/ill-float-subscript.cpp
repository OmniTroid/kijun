// expect: ill-formed
// [expr.sub]/2, [expr.add]/1: the other operand shall be of integral or unscoped enumeration type
int main() { int a[2] = {1, 2}; return a[1.0]; }
