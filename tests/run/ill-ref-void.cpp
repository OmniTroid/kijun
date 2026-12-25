// expect: ill-formed
// [dcl.ref]/1: no reference to void
void f(void& v); int main() { return 0; }
