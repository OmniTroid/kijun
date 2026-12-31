// expect: ill-formed
// [dcl.spec.general]/1, [dcl.align]/1: after a class-specifier, to the class type in the declaration
struct S { int v; } alignas(8) s;
int main() { return 0; }
