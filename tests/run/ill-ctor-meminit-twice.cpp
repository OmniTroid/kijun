// expect: ill-formed
// [class.base.init]/5: two mem-initializers for one member
struct S { int a; S() : a(1), a(2) {} }; int main() { S a; return 0; }
