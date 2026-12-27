// expect: ill-formed
// [expr.unary.general]/1, [dcl.name]/1: X(void) is no nofun-type-id, and as an expression it does not parse
struct X { int a, b; };
int main() { return sizeof(X(void)); }
