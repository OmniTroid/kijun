// expect: not in the reference yet
// [expr.context]/1 (S64): an array new-expression in an unevaluated operand
int main() { int n = 2; return sizeof(new int[n]) == sizeof(int*) ? 0 : 1; }
