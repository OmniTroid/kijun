// expect: ill-formed
// [basic.indet]/2, [expr.const.core]/2 (S64): a default-initialized element of an array of int has an indeterminate value
constexpr int f() { int* p = new int[2]; int v = p[1]; delete[] p; return v; }
static_assert(f() == 1);
int main() { return 0; }
