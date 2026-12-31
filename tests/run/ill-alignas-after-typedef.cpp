// expect: ill-formed
// [dcl.spec.general]/1, [dcl.align]/1 (S77): after the decl-specifier typedef, it appertains to the type
typedef alignas(8) int T;
int main() { return 0; }
