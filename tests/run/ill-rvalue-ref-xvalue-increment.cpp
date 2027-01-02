// expect: ill-formed
// [expr.pre.incr]/1 (S90): the operand of ++ is a modifiable lvalue, not an xvalue
int main() { int x = 0; ++static_cast<int&&>(x); return x; }
