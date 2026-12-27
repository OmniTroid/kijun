// expect: ill-formed
// [dcl.stc]/4: static on a parameter, after a type name
struct S { int a; };
void f(S static s) { }
int main() { return 0; }
