// expect: exit 0
// [basic.indet]/2, [expr.const.core]/2 (S72): init-auto of an indeterminate or erroneous unsigned char in a constant evaluation is no undefined or erroneous behavior
constexpr int f() { unsigned char c; unsigned char d = c; (void)d; return 1; }
static_assert(f() == 1);
int main() { return 0; }
