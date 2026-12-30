// expect: undefined
// [expr.delete]/2 (S64): a pointer to the second element is not the pointer value the array new-expression gave
int main() { int* p = new int[3]; delete[] (p + 1); return 0; }
