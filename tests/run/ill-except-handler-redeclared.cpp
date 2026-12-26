// expect: ill-formed
// [basic.scope.block]/1: a handler and its compound-statement are one block scope, so a declaration of
// the handler's variable's name in the compound-statement conflicts with it ([basic.scope.scope]/4).
int main() { try { } catch (int e) { int e = 1; return e; } return 0; }
