// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2: the lvalue-to-rvalue conversion of a non-active member of a union
union U { int a; int b; };
constexpr U u{1};
static_assert(u.b == 0);
int main() { return 0; }
