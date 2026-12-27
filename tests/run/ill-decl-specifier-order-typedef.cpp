// expect: ill-formed
// [dcl.stc]/1: a storage-class-specifier with the typedef specifier, after a type name
struct S { int a; };
S static typedef T;
int main() { return 0; }
