// expect: ill-formed
// [expr.prim.id.general], [basic.namespace.general]/1: a namespace-name is not an expression
namespace N { int x = 1; }
int main() { return N; }
