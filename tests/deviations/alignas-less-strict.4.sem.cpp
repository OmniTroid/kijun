// expect: ill-formed
// [dcl.align]/5 (S79): a condition-declaration's alignment-specifier, appertaining to the decision variable (MODEL.md 14's
// S79 [I]), not less strict than the alignment the variable would have without it
int main() { if (alignas(1) int i = 1) return i - 1; return 0; }
