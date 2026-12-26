// expect: ill-formed
// [basic.lookup.general]/4, [class.qual]/1: `S::x` finds the data member, the member class discarded, so
// it names no type
struct S { int x; struct x { int v; }; };
int f() { S::x v; return 0; }
int main() { return 0; }
