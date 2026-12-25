// expect: ill-formed
// [expr.rel]/2: pointers to members are not ordered
struct S { int a, b; }; int main() { return &S::a < &S::b; }
