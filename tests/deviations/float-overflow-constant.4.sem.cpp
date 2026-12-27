// expect: ill-formed
// [expr.const.core]/2, [dcl.pre]/13: the condition of a static_assert-declaration is not a constant expression when
// an arithmetic operation on finite operands gives an infinity
static_assert(1e308 * 10 > 0);
int main() { return 0; }
