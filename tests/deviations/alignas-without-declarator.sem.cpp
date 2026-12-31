// expect: ill-formed
// [dcl.pre]/1, /4: a simple-declaration has an attribute-specifier-seq at its start only with an init-declarator-list
alignas(8) struct S { int v; };
int main() { return 0; }
