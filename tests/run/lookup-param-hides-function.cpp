// expect: exit 7
// [basic.scope.hiding]/1: a parameter or a local variable hides the function of the same name
int f(int f) { return f * 2; }
int g() { int g = 3; return g; }
int main() { return f(2) + g(); }
