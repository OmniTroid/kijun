// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2: a modification of an object whose lifetime did not begin within the evaluation
int y;
static_assert((y = 1));
int main() { return 0; }
