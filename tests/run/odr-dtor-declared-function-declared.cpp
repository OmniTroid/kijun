// expect: exit 0
// [stmt.return]/3 is about return statements: a function declared and never defined or called invokes no destructor (S89)
struct S { ~S(); };
S f();
int main() { return 0; }
