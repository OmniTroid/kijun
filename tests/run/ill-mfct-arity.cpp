// expect: ill-formed
// [expr.call]/7: wrong number of arguments
struct S { int f(int a) { return a; } }; int main() { S s; return s.f(); }
