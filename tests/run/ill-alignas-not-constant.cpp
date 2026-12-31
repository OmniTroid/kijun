// expect: ill-formed
// [dcl.align]/2 (S77): the constant-expression of an alignment-specifier shall be an integral constant expression
int n = 8;
struct S { alignas(n) int v; };
int main() { return 0; }
