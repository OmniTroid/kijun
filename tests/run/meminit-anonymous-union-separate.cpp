// expect: exit 3
// [class.base.init]/10: a member of each of two anonymous union members is initialized: each is a
// different union, so no union has more than one member initialized
struct S { union { int a; char b; }; union { int c; char d; }; S() : a(1), d(2) {} };
int main() { S s; return s.a + s.d; }
