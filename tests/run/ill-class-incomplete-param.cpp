// expect: ill-formed
// [dcl.fct.def.general]/2: a definition with an incomplete parameter type
struct S; int f(S s) { return 0; } int main() { return 0; }
