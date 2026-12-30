// expect: ill-formed
// [expr.const.core]/2 (S64): an array delete expression that does not deallocate a region of storage allocated within the
// evaluation
constexpr int f() { int a[2] = {1, 2}; int* p = a; delete[] p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
