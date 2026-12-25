// expect: ill-formed
// [class.base.init]/2: a mem-initializer names a non-static data member
struct S { int a; static int n; S() : n(1), a(0) {} }; int S::n = 0; int main() { S s; return s.a; }
