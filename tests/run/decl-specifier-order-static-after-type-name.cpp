// expect: not in the reference yet
// [dcl.spec.general]/1: static after a type name, which the subset does not take (MODEL.md 14 [I])
struct S { int x; };
S static s;
int main() { return s.x; }
