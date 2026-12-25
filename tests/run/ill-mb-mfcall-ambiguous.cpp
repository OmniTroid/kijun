// expect: ill-formed
// [expr.ref]/9: f is a member of A, an ambiguous base of D, the designating class
struct A { int f() { return 1; } };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; return d.f(); }
