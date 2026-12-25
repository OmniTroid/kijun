// expect: ill-formed
// [expr.ref]/5: member access into an incomplete class
struct S; int f(S* p) { return p->x; } struct S { int x; }; int main() { S s{1}; return f(&s); }
