// expect: ill-formed
// [dcl.fct.def.general]/2: a parameter of a function definition does not have an abstract class type
struct S { virtual int f() = 0; };
int g(S s) { return 0; }
int main() { return 0; }
