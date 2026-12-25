// expect: not in the reference yet
// [class.base.init]/2, [class.union.anon]/1: a mem-initializer names a variant member, a member of
// an anonymous union member of the class
struct S { union { int a; char b; }; S() : a(3) {} };
int main() { S s; return s.a; }
