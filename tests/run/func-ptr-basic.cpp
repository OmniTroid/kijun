// expect: exit 3
// [dcl.fct], [conv.func], [expr.call]/1 (S92; before, a stop): a pointer to function initialized by the function-to-pointer
// conversion of a function lvalue, called through the pointer
int g(int x) { return x; }
int main() { int (*p)(int) = g; return p(3); }
