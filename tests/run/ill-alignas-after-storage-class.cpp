// expect: ill-formed
// [dcl.spec.general]/1, [dcl.align]/1 (S77): an attribute-specifier-seq after a decl-specifier appertains to the type
static alignas(8) int x;
int main() { return 0; }
