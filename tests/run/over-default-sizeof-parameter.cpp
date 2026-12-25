// expect: exit 4
// [dcl.fct.default]/9 (example): a parameter may appear in a default argument as an unevaluated operand
int h(int a, int b = sizeof(a)) { return b; }
int main() { return h(1); }
