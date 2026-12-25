// expect: ill-formed
// [stmt.select]: a condition of class type
struct S { int a; }; int main() { S s{}; if (s) return 1; return 0; }
