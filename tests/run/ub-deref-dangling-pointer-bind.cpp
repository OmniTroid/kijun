// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.compound]/6, [expr.unary.op]/1: an indirection through a pointer to a local of a function whose call has ended
// is undefined, even where the lvalue is only bound to a reference (a reference's own glvalue is not an indirection,
// ref-dangling-result-bound.cpp)
int* f() { int x = 1; return &x; }
int main() { int& r = *f(); (void)r; return 0; }
