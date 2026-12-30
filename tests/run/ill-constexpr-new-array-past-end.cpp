// expect: ill-formed
// [expr.add]/4, [expr.const.core]/2 (S64): a read through a pointer past the end of the array object
constexpr int f() { int* p = new int[2]{1, 2}; int v = p[2]; delete[] p; return v; }
static_assert(f() == 1);
int main() { return 0; }
