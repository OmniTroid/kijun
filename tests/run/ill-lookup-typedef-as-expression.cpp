// expect: ill-formed
// [expr.prim.id.unqual]/1: a typedef-name is not an expression
typedef int T;
int main() { return T; }
