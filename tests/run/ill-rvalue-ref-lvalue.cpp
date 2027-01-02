// expect: ill-formed
// [dcl.init.ref]/5.4 (S90): an rvalue reference shall not bind to an lvalue of a reference-related type
int main() { int i = 1; int&& r = i; return r; }
