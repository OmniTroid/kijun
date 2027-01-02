// expect: ill-formed
// [class.static.mfct]/2 (note), [dcl.fct]/11: a static member function cannot be const
struct S { static int f() const { return 1; } }; int main() { return S::f(); }
