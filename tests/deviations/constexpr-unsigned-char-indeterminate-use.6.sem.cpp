// expect: exit 0
// [basic.indet]/2, [expr.const.core]/2 (S72): cast of an indeterminate or erroneous unsigned char in a constant evaluation is no undefined or erroneous behavior
constexpr int f() { unsigned char c; unsigned char d = (unsigned char)c; unsigned char e = static_cast<unsigned char>(c); (void)d; (void)e; return 1; }
static_assert(f() == 1);
int main() { return 0; }
