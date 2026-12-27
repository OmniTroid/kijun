// expect: ill-formed
// [dcl.stc]/1: a storage-class-specifier with the typedef specifier, before a class-specifier in a member-declaration
struct O { static typedef struct S { int a; } T; };
int main() { return 0; }
