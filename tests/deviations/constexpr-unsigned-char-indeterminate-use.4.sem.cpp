// expect: exit 0
// [basic.indet]/2, [expr.const.core]/2 (S72): cond of an indeterminate or erroneous unsigned char in a constant evaluation is no undefined or erroneous behavior
constexpr int f(bool b) { unsigned char c, e = 2; unsigned char d = b ? c : e; unsigned char g = b ? c : (unsigned char)1; (void)d; (void)g; return 1; }
static_assert(f(true) == 1);
int main() { return 0; }
