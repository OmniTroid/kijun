// expect: ill-formed
// [expr.delete]/2, [expr.const.core]/2 (S64): an array delete expression of the pointer a non-array new-expression gave has
// undefined behavior, so it is no core constant expression
constexpr int f() { int* p = new int; delete[] p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
