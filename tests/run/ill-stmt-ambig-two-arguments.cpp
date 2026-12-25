// expect: ill-formed
// [stmt.ambig]/2, [expr.type.conv]/2: `T(a, b);` cannot be a declaration; as an expression it
// converts two expressions to a type that is not a class
typedef int T;
int main() { int a = 1, b = 2; T(a, b); return a + b; }
