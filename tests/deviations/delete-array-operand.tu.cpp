// [expr.delete]/1, [basic.lval]/6 (S63): the array-to-pointer conversion makes the operand a prvalue of type int*, so the
// translation unit is well-formed (an evaluation of f(true) would have undefined behavior, [expr.delete]/2)
void f(bool b) { int a[2] = {1, 2}; if (b) delete a; }
