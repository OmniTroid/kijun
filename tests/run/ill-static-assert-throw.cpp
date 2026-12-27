// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2: the construction of an exception object not destroyed within the evaluation
static_assert((throw 1, true));
int main() { return 0; }
