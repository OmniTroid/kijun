// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2: an operation with undefined behavior ([expr.mul]/4)
static_assert(1 / 0);
int main() { return 0; }
