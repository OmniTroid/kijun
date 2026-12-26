// expect: exit 1
// [class.base.init]/2: the mem-initializer-id `x` finds the data member, the member class of its name
// discarded ([basic.lookup.general]/4)
struct S { struct x { int v; }; int x; S() : x(1) {} };
int main() { S s; return s.x; }
