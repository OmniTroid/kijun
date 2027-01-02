// expect: ill-formed
// [over.ics.ref]/3, [dcl.init.ref]/5.4 (S90): an lvalue argument for a parameter of rvalue reference type
int f(int&& x) { return x; } int main() { int i = 1; return f(i); }
