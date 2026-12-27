// expect: not in the reference yet
// [expr.const.core]/2, [class.bit]: a bit-field of a class temporary (the machine decides bit-field values, MODEL.md 14)
struct S { int v; unsigned b : 3; };
static_assert(S{1, 5}.b == 5);
int main() { return 0; }
