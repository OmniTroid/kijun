// expect: ill-formed
// [basic.scope.block]/2: a declaration in the outermost block of the else substatement conflicts with the condition's
// (the draft's example)
int f() { return 0; }
int main() { if (int x = f()) { return 1; } else { int x = 3; return x; } }
