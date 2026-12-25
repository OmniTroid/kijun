// expect: ill-formed
// [expr.call]/7: the parameter is copy-initialized; a pointer does not convert to int
struct S { int f(int a) { return a; } }; int main() { S s; return s.f(&s); }
