// expect: exit 0
// [expr.unary.general]/1, [dcl.ambig.res]/2: sizeof(X()) is an unevaluated operand, a prvalue that is not materialized,
// so no object is created and the deleted destructor is not potentially invoked ([class.temporary]/1, MODEL.md 14 [I])
struct X { int a, b; ~X() = delete; };
int main() { return sizeof(X()) == sizeof(X) ? 0 : 1; }
