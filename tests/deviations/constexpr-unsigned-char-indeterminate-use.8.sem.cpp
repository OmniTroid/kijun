// expect: exit 0
// [basic.indet]/2, [expr.const.core]/2 (S72): return of an indeterminate or erroneous unsigned char in a constant evaluation is no undefined or erroneous behavior
constexpr unsigned char h() { unsigned char c; return c; }
constexpr int f() { unsigned char d = h(); (void)d; return 1; }
static_assert(f() == 1);
int main() { return 0; }
