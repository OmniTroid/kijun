// expect: ill-formed
// [expr.const.core]/2 (S64): the storage the array new-expression allocates is not deallocated within the evaluation
constexpr int f() { int* p = new int[2]; (void)p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
