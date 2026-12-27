// expect: ill-formed
// [expr.const.core]/2, [class.union.general]/2: the lvalue-to-rvalue conversion of a non-active member of a union
// temporary
union U { int a; long b; };
static_assert(U{3}.b == 3);
int main() { return 0; }
