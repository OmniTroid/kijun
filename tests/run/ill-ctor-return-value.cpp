// expect: ill-formed
// [stmt.return]/2: a return statement with an operand in a constructor
struct S { int a; S() { return 1; } }; int main() { S s; return 0; }
