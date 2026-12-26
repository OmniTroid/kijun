// expect: exit 1
// [class.temporary]/1, [expr.sizeof]/1: the operand X{} of sizeof is not materialized, so no object is
// created and the deleted destructor is not potentially invoked ([class.dtor]/14). (`sizeof(X())` would be
// sizeof of the type-id "function returning X", [dcl.ambig.res]/2, ill-formed: catalogue sizeof-function-type.)
struct X { ~X() = delete; };
int main() { return sizeof(X{}); }
