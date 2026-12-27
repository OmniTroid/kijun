// expect: ill-formed
// [dcl.typedef]/4, [dcl.type.cv]/1: the object of an unnamed class defined after `const` in a typedef
// declaration is const
typedef const struct { int a; } CT;
int main() { CT x{1}; x.a = 2; return 0; }
