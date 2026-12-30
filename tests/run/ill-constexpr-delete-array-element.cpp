// expect: ill-formed
// [expr.delete]/2, [expr.const.core]/2 (S64): a pointer to the second element is not the value the array new-expression gave
constexpr int f() { int* p = new int[2]; delete[] (p + 1); return 1; }
static_assert(f() == 1);
int main() { return 0; }
