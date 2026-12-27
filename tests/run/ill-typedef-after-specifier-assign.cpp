// expect: ill-formed
// [dcl.spec.general]/1, [dcl.typedef]/2: `const typedef int CI;` makes CI an alias of const int
const typedef int CI;
int main() { CI x = 1; x = 2; return x; }
