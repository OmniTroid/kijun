// expect: ill-formed
// [expr.ref]/8: a non-static member function named without being called
struct S { int f() { return 1; } }; int main() { S s; s.f; }
