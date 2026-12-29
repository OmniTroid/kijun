// expect: exit 1
// [dcl.ref]/6, [basic.compound]/6: the address of the object a dangling reference result designates is not valid in the
// context of a later evaluation, and its equality comparison is implementation-defined (MODEL.md 9.2 [I]: compared as a
// pointer to its object; GCC's binary makes the reference refer to the null pointer value, which compares equal to itself)
int& f() { int x = 1; int& q = x; return q; }
int main() { int& r = f(); return &r == &r; }
