// expect: ill-formed
// [dcl.align]/5: for a member
struct S { alignas(1) int v; };
int main() { return 0; }
