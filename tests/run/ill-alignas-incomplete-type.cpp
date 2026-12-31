// expect: ill-formed
// [dcl.align]/3, [expr.alignof]/1 (S77): alignas(T) is alignas(alignof(T)), of a complete object type
struct I;
alignas(I) char c[8];
int main() { return 0; }
