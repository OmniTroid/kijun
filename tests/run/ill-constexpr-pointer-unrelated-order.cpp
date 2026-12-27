// expect: ill-formed
// [expr.rel]/4, /5: neither of two pointers to unrelated objects is required to compare greater, so the result is
// unspecified, not a constant expression ([expr.const.core]/2)
int g, h;
static_assert(&g < &h || &g > &h);
int main() { return 0; }
