// expect: ill-formed
// [dcl.fct.spec]/2: `virtual` only on a non-static member function, in either order
struct A { static virtual int f(); };
int main() { return 0; }
