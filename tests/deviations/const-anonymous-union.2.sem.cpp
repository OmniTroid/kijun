// expect: ill-formed
// [dcl.type.cv]/1, [class.union.anon]/1, /2: `const` on a static anonymous union of a namespace
static const union { int a; };
int main() { return a; }
