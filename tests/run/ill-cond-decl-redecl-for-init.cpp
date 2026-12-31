// expect: ill-formed
// [stmt.for]/1, [basic.scope.scope]/4: the init-statement is in the same scope as the condition
int main() { for (int i = 0; int i = 1;) return i; return 0; }
