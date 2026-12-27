// expect: ill-formed
// [expr.unary.general]/1, [dcl.name]/1: int(int) is no nofun-type-id, and as an expression it does not parse
int main() { return sizeof(int(int)); }
