// expect: not in the reference yet
// [dcl.typedef]/2, /4: an unnamed class defined after `const` in an alias-declaration stops as one at the
// start of it does (S38's [I])
using CT = const struct { int a; };
int main() { CT x{1}; return x.a - 1; }
