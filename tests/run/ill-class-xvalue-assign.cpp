// expect: ill-formed
// [expr.assign]/1: a member of a class prvalue is an xvalue
struct S { int x; }; S f() { return {1}; } int main() { f().x = 2; return 0; }
