// expect: ill-formed
// [stmt.if]/3, [basic.scope.scope]/4: the init-statement is in the same scope as the condition, so a condition that
// redeclares its name conflicts
int main() { if (int x = 1; int x = 2) return x; return 0; }
