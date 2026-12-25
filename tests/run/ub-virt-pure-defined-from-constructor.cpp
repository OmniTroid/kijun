// expect: undefined
// [class.abstract]/6: undefined even though the pure virtual function is defined
struct S { virtual int f() = 0; S() { f(); } };
int S::f() { return 3; }
struct Q : S { int f() override { return 1; } };
int main() { Q q; return 0; }
