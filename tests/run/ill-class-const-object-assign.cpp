// expect: ill-formed
// [expr.ref]/8: a member of a const object is const
struct S { int x; }; int main() { const S s{}; s.x = 1; return 0; }
