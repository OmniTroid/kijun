// expect: undefined
// [class.abstract]/6: a virtual call of a pure virtual function from a constructor of the abstract
// class, through a member function ([class.cdtor]/4: the final overrider in S is S::f)
struct S { virtual int f() = 0; int g() { return f(); } S() { g(); } };
struct Q : S { int f() override { return 1; } };
int main() { Q q; return 0; }
