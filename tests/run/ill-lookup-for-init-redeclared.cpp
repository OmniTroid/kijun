// expect: ill-formed
// [basic.scope.block]/2: a declaration in the substatement of a `for` statement conflicts with one in
// its init-statement
int main() { int s = 0; for (int i = 0; i < 2; i++) { int i = 5; s += i; } return s; }
