// expect: ill-formed
// [dcl.stc]/1: at most one storage-class-specifier, after a type name
struct S { int a; };
S extern static s;
int main() { return 0; }
