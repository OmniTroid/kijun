// expect: ill-formed
// [expr.unary.op]/3 (S90): the operand of & is an lvalue, not an xvalue
int x; int&& f() { return static_cast<int&&>(x); } int main() { int* p = &f(); return *p; }
