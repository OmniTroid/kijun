// expect: ill-formed
// [basic.scope.block]/2: a declaration in the outermost block of an if statement's substatement conflicts with the
// condition's (the draft's example)
int f() { return 1; }
int main() { if (int x = f()) { int x = 2; return x; } return 0; }
