// expect: exit 6
// [expr.const.core]/2: a pointer parameter pointing to a local of the evaluation, written through (a modification of an
// object whose lifetime began within it), and pointers compared within one array (S53)
constexpr void fill(int* p, int n, int v) { for (int* q = p; q != p + n; ++q) *q = v++; }
constexpr int f() { int a[3] = {}; fill(a, 3, 1); return a[0] + a[1] + a[2] + (a < a + 1) - 1; }
static_assert(f() == 6);
int main() { return f(); }
