// expect: undefined
// [expr.delete]/2 (S64): the operand of an array delete expression points to the first element of an array with static
// storage duration
int g[3];
int main() { int* q = g; delete[] q; return 0; }
