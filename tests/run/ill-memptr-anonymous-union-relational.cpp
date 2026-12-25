// expect: ill-formed
// [expr.rel]/2: pointers to members, also of members of one anonymous union, are not ordered
struct S { union { int a; int b; }; };
int main() { return &S::a < &S::b; }
