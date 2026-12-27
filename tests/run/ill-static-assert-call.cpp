// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2: an invocation of a non-constexpr function is not a constant expression
int f() { return 1; }
static_assert(f() == 1);
int main() { return 0; }
