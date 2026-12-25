// expect: ill-formed
// [expr.sizeof]/1, [expr.assign]/1: an assignment to a bit-field is a bit-field
struct S { unsigned u : 8; } s; int main() { return sizeof(s.u = 1) - 1; }
