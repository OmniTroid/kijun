// expect: ill-formed
// [expr.sizeof]/1: sizeof of a glvalue that designates a bit-field
struct S { int b : 3; } s; int main() { return sizeof(s.b); }
