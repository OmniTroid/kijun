// expect: undefined
// [expr.delete]/2 (S64): a single-object delete expression whose operand is the pointer value an array new-expression gave
int main() { int* p = new int[2]; delete p; return 0; }
