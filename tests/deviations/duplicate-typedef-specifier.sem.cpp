// expect: ill-formed
// [dcl.spec.general]/2: at most one typedef in a decl-specifier-seq
typedef struct { int a; } typedef T;
int main() { T t{1}; return t.a - 1; }
