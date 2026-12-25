// expect: ill-formed
// [basic.scope.block]/2: a declaration in the outermost block of a function body conflicts with a
// parameter
int f(int x) { int x = 2; return x; }
int main() { return f(1); }
