// expect: ill-formed
// [expr.ref]: no member of that name
struct S { int a; }; int main() { S s{}; return s.b; }
