// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2, [expr.const.init]/7: the lvalue-to-rvalue conversion of a variable that is
// not usable in constant expressions
int x = 0;
static_assert(x == 0);
int main() { return 0; }
