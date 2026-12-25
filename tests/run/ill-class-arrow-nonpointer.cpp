// expect: ill-formed
// [expr.ref]/2: the operand of -> is a pointer
struct S { int x; }; int main() { S s{}; return s->x; }
