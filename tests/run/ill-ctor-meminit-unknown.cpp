// expect: ill-formed
// [class.base.init]/2: a mem-initializer-id that names no member
struct S { int a; S() : b(1) {} }; int main() { S a; return 0; }
