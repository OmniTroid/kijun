// expect: exit 0
// [basic.indet]/2, [expr.const.core]/2 (S72): param of an indeterminate or erroneous unsigned char in a constant evaluation is no undefined or erroneous behavior
constexpr int h(unsigned char x) { unsigned char y = x; (void)y; return 1; }
constexpr int f() { unsigned char c; return h(c); }
static_assert(f() == 1);
int main() { return 0; }
