// expect: ill-formed
// [expr.unary.op]/3: the address of an xvalue
struct S { int x; }; S f() { return {1}; } int main() { int* p = &f().x; return *p; }
