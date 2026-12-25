// expect: ill-formed
// [expr.call]/7: a parameter of abstract class type in a call of a function only declared
struct S { virtual int f() = 0; };
struct Q : S { int f() override { return 1; } };
int g(S);
int main() { Q q; return g(q); }
