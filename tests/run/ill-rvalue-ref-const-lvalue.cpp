// expect: ill-formed
// [dcl.init.ref]/5.4 (S90): nor a const lvalue
int main() { const int c = 2; int&& r = c; return r; }
