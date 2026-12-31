// expect: ill-formed
// [dcl.align]/1: not to a member function
struct S { alignas(8) int f() { return 0; } };
int main() { return 0; }
