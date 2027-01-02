// expect: ill-formed
// [dcl.init.ref]/5.4 (S90): nor to an lvalue of a derived class
struct S { int v; }; struct D : S {}; int main() { D d{}; S&& s = d; return s.v; }
