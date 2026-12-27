// expect: ill-formed
// [expr.unary.general]/1, [expr.alignof]/1: the operand of alignof is a nofun-type-id, which X(void) is not ([dcl.name]/1)
struct X { int a, b; };
int main() { return alignof(X(void)); }
