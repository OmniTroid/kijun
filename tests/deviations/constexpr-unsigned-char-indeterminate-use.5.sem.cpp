// expect: exit 0
// [basic.indet]/2, [expr.const.core]/2 (S72): comma of an indeterminate or erroneous unsigned char in a constant evaluation is no undefined or erroneous behavior
constexpr int f() { unsigned char c; unsigned char d = (0, c); unsigned char g = (1, (unsigned char)c); (void)d; (void)g; return 1; }
static_assert(f() == 1);
int main() { return 0; }
