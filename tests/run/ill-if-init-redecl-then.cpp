// expect: ill-formed
// [basic.scope.block]/2: a declaration in the outermost block of an if statement's substatement conflicts with the
// init-statement's
int main() { if (int x = 1; x) { int x = 2; return x; } return 0; }
