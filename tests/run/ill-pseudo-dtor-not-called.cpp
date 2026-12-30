// expect: ill-formed
// [expr.prim.id.dtor]/2, [expr.ref]/4 (S61): a pseudo-destructor is only the postfix-expression of a call
using I = int;
int main() { int i = 1; (void)i.~I; return 0; }
