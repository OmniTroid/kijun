// expect: ill-formed
// [expr.ref]/5: a member function called for an object of incomplete type
struct S; int f(S& s) { return s.g(); } struct S { int g() { return 1; } }; int main() { return 0; }
