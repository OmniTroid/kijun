// expect: undefined: indirection through a null pointer [expr.unary.op]/1
// [expr.unary.op]/1: a member function called through a null pointer
struct S { int get() const { return 1; } }; int main() { S* p = nullptr; return p->get(); }
