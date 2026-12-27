// expect: exit 1
// [class.temporary]/1, [expr.sizeof]/1: the operand X{} of sizeof is not materialized, so no object is
// created and the deleted destructor is not potentially invoked ([class.dtor]/14). (`sizeof(X())` is the same
// case, [dcl.ambig.res]/2 and [dcl.name]/1 making `X()` an expression: catalogue sizeof-function-type, probe 2.)
struct X { ~X() = delete; };
int main() { return sizeof(X{}); }
