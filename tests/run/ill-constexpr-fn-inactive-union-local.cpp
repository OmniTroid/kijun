// expect: ill-formed
// [expr.const.core]/2, [class.union.general]/2: an lvalue-to-rvalue conversion of a non-active member of a local union
union U { int i; long l; };
constexpr long f() { U u = {1}; return u.l; }
static_assert(f() == 0);
int main() { return 0; }
