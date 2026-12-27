// expect: ill-formed
// [dcl.fct.spec]/1: `virtual` in a member-declaration that defines a class after `const` and declares a data
// member
struct X { virtual const struct S { int a; } s; };
int main() { return 0; }
