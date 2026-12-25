// expect: ill-formed
// [basic.def.odr]/10: a default member initializer of a local class odr-uses a variable of the enclosing function; Clang diagnoses it only where the initializer is used
int main() { int x = 1; struct L { int a = x; }; return 0; }
