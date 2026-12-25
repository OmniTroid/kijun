// expect: ill-formed
// [expr.prim.this]/5, [dcl.init.ref]/5: `this` in a default member initializer is a prvalue, to which a reference to non-const does not bind
struct S { S*& p = this; }; int main() { S s; return 0; }
