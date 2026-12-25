// expect: ill-formed
// [expr.ref]/8: a nested type named by member access
struct A { struct B { }; }; int main() { A a; a.B; return 0; }
