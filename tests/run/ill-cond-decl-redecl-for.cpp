// expect: ill-formed
// [basic.scope.block]/2: a declaration in the outermost block of a for statement's substatement conflicts with the condition's
int main() { for (int i = 0; int k = 1 - i; ++i) { int k = 2; } return 0; }
