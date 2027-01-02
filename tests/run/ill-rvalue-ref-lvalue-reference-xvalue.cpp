// expect: ill-formed
// [dcl.init.ref]/5.2 (S90): an lvalue reference to non-const does not bind an xvalue
int x; int&& f() { return static_cast<int&&>(x); } void g(int&) {} int main() { g(f()); return 0; }
