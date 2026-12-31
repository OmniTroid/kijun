// expect: ill-formed
// [dcl.align]/3, [expr.alignof]/1 (S77): void is an incomplete type
alignas(void) char c[8];
int main() { return 0; }
