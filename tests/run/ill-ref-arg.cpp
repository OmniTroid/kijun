// expect: ill-formed
// [dcl.init.ref]/5 with [expr.call]/6
void f(int& x) { x = 1; } int main() { f(3); return 0; }
