// expect: ill-formed
// [class.mem.general]/8: a member typedef-name, here a typedef name for linkage purposes, is not declared
// twice, not even as the same type
struct S { typedef struct { int a; } T; typedef T T; };
int main() { return 0; }
