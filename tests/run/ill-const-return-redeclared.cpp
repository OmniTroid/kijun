// expect: ill-formed
// [dcl.fct]/1, [basic.link]/11: the return type, its const included, is part of the function type, so
// `const int f();` and `int f()` give one function two types; was accepted before S39
const int f();
int f() { return 1; }
int main() { return f(); }
