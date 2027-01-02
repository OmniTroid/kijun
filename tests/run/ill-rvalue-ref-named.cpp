// expect: ill-formed
// [expr.prim.id.unqual]/3, [dcl.init.ref]/5.4 (S90): a named rvalue reference is an lvalue
int main() { int&& r = 1; int&& q = r; return q; }
