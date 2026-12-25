// expect: ill-formed
// [class.base.init]/8: a mem-initializer binds a reference member to a temporary
struct S { const int& r; S() : r(5) {} }; int main() { S a; return 0; }
