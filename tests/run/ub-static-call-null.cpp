// expect: undefined: indirection through a null pointer [expr.unary.op]/1
// [class.static.general]/1, [expr.ref]/2: the object expression of a static member call is evaluated, and E1->f() is (*E1).f()
struct S { static int f() { return 1; } }; int main() { S* p = nullptr; return p->f(); }
