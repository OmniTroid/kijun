// expect: ill-formed
// [expr.sizeof]/1, [expr.comma]/1: the comma's right operand is a bit-field
struct S { int a : 3; int b; } s; int main() { return sizeof((s.b, s.a)); }
