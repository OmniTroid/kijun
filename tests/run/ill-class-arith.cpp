// expect: ill-formed
// [expr.add]: class operands
struct S { int a; }; int main() { S s{}; return (s + 1).a; }
