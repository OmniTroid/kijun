// expect: ill-formed
// [expr.mptr.oper]/6: with a prvalue object the result is an xvalue
struct S { int a; }; S f() { return {}; } int main() { int S::* p = &S::a; f().*p = 1; return 0; }
