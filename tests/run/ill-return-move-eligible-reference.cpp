// expect: ill-formed
// [expr.prim.id.unqual]/15, [stmt.return]/2, [dcl.init.ref]/5: `x`, a variable with automatic storage duration, is
// move-eligible as the operand of a return statement, an xvalue, to which a non-const lvalue reference does not bind
// (before S54 an lvalue, and the program was accepted)
int& f() { int x = 1; return x; }
int main() { return 0; }
