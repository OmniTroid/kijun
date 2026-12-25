// expect: ill-formed
// [expr.unary.op]/3, [class.bit]/3: no pointer to a bit-field, also in the definition of its class
struct S { int b : 3; static inline int S::* p = &S::b; };
int main() { return 0; }
