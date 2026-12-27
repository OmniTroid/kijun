// expect: ill-formed
// [dcl.typedef]/1: a typedef declaration without a declarator, whose decl-specifier-seq defines an unnamed class, at block scope
int main() { typedef struct { int a; }; return 0; }
