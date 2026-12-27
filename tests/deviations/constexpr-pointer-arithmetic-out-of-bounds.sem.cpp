// expect: ill-formed
// [expr.add]/4: `a + 4` for an array of three elements has undefined behavior, so it is not a constant expression
// ([expr.const.core]/2). GCC accepts it (catalogue entry constexpr-pointer-arithmetic-out-of-bounds).
int a[3];
constexpr int* p = a + 4;
int main() { return 0; }
