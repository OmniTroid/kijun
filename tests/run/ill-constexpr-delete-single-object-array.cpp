// expect: ill-formed
// [expr.delete]/2, [expr.const.core]/2 (S64): a single-object delete expression of the pointer an array new-expression gave
constexpr int f() { int* p = new int[2]; delete p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
