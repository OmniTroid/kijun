// expect: exit 3
// [class.base.init]/2, /5, [class.union.anon]/1, /4: a mem-initializer names a variant member, a
// member of an anonymous union member of the class, which it initializes, making it the active
// member ([basic.life]/2)
struct S { union { int a; char b; }; S() : a(3) {} };
int main() { S s; return s.a; }
