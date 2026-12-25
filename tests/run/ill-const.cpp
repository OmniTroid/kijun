// expect: ill-formed
// [expr.assign]/1: the left operand must be a modifiable lvalue
int main() { const int c = 1; c = 2; return c; }
