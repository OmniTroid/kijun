// expect: ill-formed
// [expr.unary.op]/3: no pointer to a bit-field member
struct S { int b : 3; }; int main() { int S::* p = &S::b; return 0; }
