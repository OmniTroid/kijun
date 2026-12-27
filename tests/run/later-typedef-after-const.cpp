// expect: not in the reference yet
// [dcl.spec.general]/1: `typedef` after another decl-specifier (`const typedef int CI;`) outside a
// declaration that defines a class or an enumeration
const typedef int CI;
int main() { CI x = 1; return x - 1; }
