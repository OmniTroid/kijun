// expect: ill-formed
// [dcl.align]/2 (S77): the constant-expression of an alignment-specifier shall be an integral constant expression
alignas(8.0) int x;
int main() { return 0; }
