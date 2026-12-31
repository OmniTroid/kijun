// expect: ill-formed
// [basic.scope.block]/2: a declaration in the outermost block of a switch statement's substatement conflicts with the condition's
int main() { switch (int x = 1) { case 1: int x = 2; return x; } return 0; }
