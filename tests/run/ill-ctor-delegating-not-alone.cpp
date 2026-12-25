// expect: ill-formed
// [class.base.init]/6: a delegating mem-initializer with another one
struct S { int a; S(int) {} S() : S(1), a(2) {} }; int main() { S a; return 0; }
