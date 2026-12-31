// expect: ill-formed
// [dcl.align]/1, [class.mem.general]/18: not to a bit-field
struct S { alignas(8) int v : 3; };
int main() { return 0; }
