// expect: ill-formed
// [expr.assign]/1 (S90): the left operand of an assignment is a modifiable lvalue, not an xvalue
int x; int&& f() { return static_cast<int&&>(x); } int main() { f() = 3; return x; }
