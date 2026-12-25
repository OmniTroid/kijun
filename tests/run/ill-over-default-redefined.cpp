// expect: ill-formed
// [dcl.fct.default]/4, [basic.def.odr]/2: a default argument cannot be supplied again, even with the
// same value
int f(int x = 1);
int f(int x = 1);
int main() { return 0; }
