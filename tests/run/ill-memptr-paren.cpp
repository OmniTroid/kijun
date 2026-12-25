// expect: ill-formed
// [expr.unary.op]/4: a parenthesized qualified-id does not form a pointer to member
struct S { int a; }; int main() { int S::* p = &(S::a); return 0; }
