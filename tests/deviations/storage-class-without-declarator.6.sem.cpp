// expect: ill-formed
// [dcl.stc]/1: static before a class-specifier in a member-declaration without a member-declarator
struct O { static struct S { int a; }; };
int main() { return 0; }
