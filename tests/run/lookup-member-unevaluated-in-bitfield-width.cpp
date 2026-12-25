// expect: exit 11
// [class.bit]/1: the width of a bit-field is a constant-expression in the member-specification;
// [expr.prim.id.general]/4: the data member before it is named there in an unevaluated operand.
// The width is 4 bits, so b holds 3, and S is one int (formerly: 'a' was not declared).
struct S { int a; int b : sizeof(a); };
int main() { S s; s.b = 3; return s.b + sizeof(S); }
