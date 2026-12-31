// expect: ill-formed
// [basic.scope.block]/2: a declaration in a while statement's substatement conflicts with the condition's
int main() { int n = 2; while (int k = n--) int k = 1; return 0; }
