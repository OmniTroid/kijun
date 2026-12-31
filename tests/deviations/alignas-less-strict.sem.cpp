// expect: ill-formed
// [dcl.align]/5: not less strict than the alignment the variable would have without it
alignas(1) int x;
int main() { return 0; }
