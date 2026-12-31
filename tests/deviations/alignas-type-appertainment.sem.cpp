// expect: ill-formed
// [dcl.spec.general]/1, [dcl.align]/1: after the decl-specifier-seq the attribute-specifier-seq appertains to the type
int alignas(8) x;
int main() { return 0; }
