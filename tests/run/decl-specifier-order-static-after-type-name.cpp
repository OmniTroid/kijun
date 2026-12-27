// expect: exit 0
// [dcl.spec.general]/1: static after a type name, as if written first ([dcl.stc]/4)
struct S { int x; };
S static s;
int main() { return s.x; }
