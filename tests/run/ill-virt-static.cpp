// expect: ill-formed
// [dcl.fct.spec]/2: `virtual` only on a non-static member function
struct A { virtual static int f(); };
int main() { return 0; }
