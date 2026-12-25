// expect: ill-formed
// [expr.unary.op]/3, [class.bit]/3: the address of a bit-field
struct S { int b : 3; } s; int main() { int* p = &s.b; return 0; }
