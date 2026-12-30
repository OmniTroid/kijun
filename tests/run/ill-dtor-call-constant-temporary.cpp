// expect: ill-formed
// [expr.const.core]/2, [expr.prim.id.dtor]/3 (S61): a temporary destroyed explicitly and at the end of the full-expression
struct S { int v = 1; };
constexpr int f() { S().~S(); return 0; }
static_assert(f() == 0);
int main() { return 0; }
