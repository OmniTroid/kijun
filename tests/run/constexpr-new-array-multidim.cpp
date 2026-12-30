// expect: exit 4
// [expr.const.core]/2, [expr.new]/11 (S64): a multidimensional array new-expression in a constant evaluation
typedef int R[3];
constexpr int f(int n) { R* p = new int[n][3]{}; p[1][2] = 4; int v = p[1][2] + p[0][0]; delete[] p; return v; }
static_assert(f(2) == 4);
int main() { return f(3); }
