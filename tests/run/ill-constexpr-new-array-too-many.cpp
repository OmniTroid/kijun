// expect: ill-formed
// [expr.new]/8, [expr.const.core]/2 (S64): at the evaluation's bound two the braced-init-list provides for three elements
constexpr int f(int n) { int* p = new int[n]{1, 2, 3}; delete[] p; return 1; }
static_assert(f(2) == 1);
int main() { return 0; }
