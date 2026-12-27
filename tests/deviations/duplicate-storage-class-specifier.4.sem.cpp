// expect: ill-formed
// [dcl.stc]/1: two static after a type name in a block
struct S { int a; };
int main() { S static static s; return 0; }
