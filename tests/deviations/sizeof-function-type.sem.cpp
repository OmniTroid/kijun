// expect: exit 0
// [expr.unary.general]/1, [dcl.name]/1, [dcl.ambig.res]/2: `X()` is no nofun-type-id, so `sizeof(X())` is sizeof of the
// expression, a value-initialized X prvalue: the size of X
struct X { int a, b; };
int main() { return sizeof(X()) == sizeof(X) ? 0 : 1; }
