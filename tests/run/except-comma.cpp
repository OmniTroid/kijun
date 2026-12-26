// expect: exit 12
// [expr.throw], [expr.comma]: a throw-expression as the right operand of the comma operator.
int main() { int r = 0; try { r = 1, throw 2; } catch (int e) { return r * 10 + e; } return 0; }
