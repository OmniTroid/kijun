// expect: ill-formed
// [class.base.init]/5: two mem-initializers for the same variant member
struct S { union { int a; char b; }; S() : a(1), a(2) {} };
int main() { S s; return s.a; }
