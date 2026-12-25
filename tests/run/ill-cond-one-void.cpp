// expect: ill-formed
// [expr.cond]/2: with one operand of type void, the other is a throw-expression
void g() {}
int main() { int x = true ? g() : 1; return x; }
