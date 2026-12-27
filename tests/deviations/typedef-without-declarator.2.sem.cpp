// expect: ill-formed
// [dcl.typedef]/1: a typedef declaration without a declarator, whose decl-specifier-seq defines an unnamed class
typedef struct { int a; };
int main() { return 0; }
