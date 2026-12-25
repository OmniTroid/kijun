// expect: ill-formed
// [expr.eq]/5, [expr.type]/5: pointers to members of two unrelated classes have no composite pointer
// type
struct A { int x; }; struct B { int y; };
int main() { return &A::x == &B::y; }
