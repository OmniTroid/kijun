// expect: not in the reference yet: line 3: a condition that declares a variable is not in the reference yet
// [stmt.pre]/1, [dcl.align]/1 (S77): a condition-declaration with an alignment-specifier
int main() { if (alignas(8) int i = 1) return i - 1; return 0; }
