// expect: ill-formed
// [expr.throw], [expr.assign]/1: a throw-expression is an assignment-expression, not the operand of a
// binary operator.
int main() { int x = 1 + throw 2; return x; }
