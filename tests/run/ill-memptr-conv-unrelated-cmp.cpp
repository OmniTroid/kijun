// expect: ill-formed
// [expr.type]/3: pointers to members of two classes neither of which is reference-related to the
// other have no composite pointer type, also when both derive from one class ([expr.eq]/5)
struct A { int a; };
struct B : A { int b; };
struct C : A { int c; };
int main() { return &B::b == &C::c; }
