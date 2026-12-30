// expect: exit 0
// [basic.indet]/2, [expr.const.core]/2 (S72): init-dyn of an indeterminate or erroneous unsigned char in a constant evaluation is no undefined or erroneous behavior
constexpr int f() { unsigned char* p = new unsigned char; unsigned char d = *p; (void)d; delete p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
