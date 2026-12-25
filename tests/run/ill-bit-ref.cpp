// expect: ill-formed
// [class.bit]/3, [dcl.init.ref]/5: a reference to non-const does not bind to a bit-field
struct S { int b : 3; } s; int main() { int& r = s.b; return r; }
