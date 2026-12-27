// expect: ill-formed
// [class.union.anon]/1: no nested types in an anonymous union
static union { int a; struct S { int b; } s; };
int main() { return 0; }
