// expect: ill-formed
// [dcl.spec.general]/1, [dcl.align]/1 (S79): in a condition-declaration too, after the decl-specifier-seq the
// attribute-specifier-seq appertains to the type
int main() { while (int alignas(8) i = 0) {} return 0; }
