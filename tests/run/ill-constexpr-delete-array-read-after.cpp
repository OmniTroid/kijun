// expect: ill-formed
// [basic.compound]/6, [expr.const.core]/2 (S64): a read through a pointer into storage an array delete expression
// deallocated
constexpr int f() { int* p = new int[2]{1, 2}; delete[] p; return p[0]; }
static_assert(f() == 1);
int main() { return 0; }
