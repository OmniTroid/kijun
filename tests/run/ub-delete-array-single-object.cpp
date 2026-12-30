// expect: undefined
// [expr.delete]/2 (S64; before, the array delete expression stopped, later-delete-array.cpp): the operand of an array delete
// expression is the pointer value a non-array new-expression gave
int main() { int* p = new int; delete [] p; return 0; }
