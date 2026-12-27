// expect: ill-formed
// [dcl.stc]/1: two static after a type name at namespace scope ([dcl.spec.general]/1)
struct S { int a; };
S static static s;
int main() { return 0; }
