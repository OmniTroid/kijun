// expect: ill-formed
// [basic.scope.hiding]/2, [basic.lookup.general]/4: once a variable hides the class, its name used
// alone finds the variable, so it does not declare an object of the class
struct S { int v; };
int main() { int S = 1; S s; return 0; }
