// expect: ill-formed
// [dcl.typedef]/1: a typedef declaration without a declarator, defining a named class
typedef struct S { int a; };
int main() { S s{1}; return s.a - 1; }
