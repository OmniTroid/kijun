// expect: ill-formed
// [expr.ref]/5: the object expression has class type
struct S { int x; }; int main() { S s{}; S* p = &s; return p.x; }
