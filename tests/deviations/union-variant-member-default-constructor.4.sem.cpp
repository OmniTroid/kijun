// expect: exit 2
// [class.default.ctor]/3, [class.union.general]/5 (S60): likewise for a class with an anonymous union member, whose default
// constructor is trivial
struct S { S() : v(1) {} int v; };
struct X { union { S s; int i; }; };
union V { X x; int k; };
int main() { V v; v.k = 1; v.x.i = 2; return v.x.i; }
