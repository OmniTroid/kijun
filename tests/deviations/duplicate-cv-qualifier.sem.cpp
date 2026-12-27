// expect: ill-formed
// [dcl.type.general]/2: `const` twice in a decl-specifier-seq
const const int x = 1;
int main() { return x - 1; }
