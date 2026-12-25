// expect: ill-formed
// [dcl.mptr]/4: no pointer to a member of reference type, also in the definition of its class
// ([expr.unary.op]/3), here in an unevaluated operand
struct S { int& r; static const int n = sizeof(&S::r); };
int main() { return 0; }
