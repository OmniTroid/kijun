// expect: ill-formed
// [dcl.fct.spec]/1: a function-specifier only in a function declaration
struct A { virtual int x; };
int main() { return 0; }
