// expect: exit 0
// [dcl.spec.general]/1, [dcl.typedef]/1: `typedef` after another decl-specifier (`const typedef int CI;`), the
// same typedef declaration as with `typedef` first (not in the reference before S40)
const typedef int CI;
int main() { CI x = 1; return x - 1; }
