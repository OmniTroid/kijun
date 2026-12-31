// expect: ill-formed
// [dcl.align]/1, [dcl.fct]/2 (S77): an alignment-specifier shall not be applied to a function parameter, at the start of its
// parameter-declaration or after its declarator-id
void f(alignas(8) int x) {}
int main() { return 0; }
