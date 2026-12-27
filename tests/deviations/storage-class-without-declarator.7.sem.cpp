// expect: ill-formed
// [dcl.stc]/1: static after a class-specifier in a member-declaration without a member-declarator ([dcl.spec.general]/1)
struct O { struct S { int a; } static; };
int main() { return 0; }
