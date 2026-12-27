// expect: ill-formed
// [expr.eq]/4: comparing the address one past the end of a complete object with the address of another complete
// object has an unspecified result, which is not a constant expression ([expr.const.core]/2)
int a[3];
int g;
static_assert(a + 3 != &g);
int main() { return 0; }
