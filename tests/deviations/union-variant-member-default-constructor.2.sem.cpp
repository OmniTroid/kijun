// expect: exit 0
// [class.default.ctor]/2, /3, [class.union.anon]/1: likewise for a static anonymous union of a namespace
struct S { int x; S() : x(3) {} };
static union { S s; int i; };
int main() { i = 0; return i; }
