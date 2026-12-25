// expect: ill-formed
// [expr.prim.id.general]/4: a member function called without an object
struct S { int f() { return 1; } }; int main() { return S::f(); }
