// expect: ill-formed
// [dcl.ambig.res]/2: in `sizeof(X())` the construct that could be a type-id is one, the type "function
// returning X"; [expr.sizeof]/1: sizeof shall not be applied to an expression of function type or a type-id
// of one
struct X { };
int main() { return sizeof(X()); }
