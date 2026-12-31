// expect: ill-formed
// [dcl.align]/1, [class.bit]/1: not to a bit-field, after its identifier
struct S { int v alignas(8) : 3; };
int main() { return 0; }
