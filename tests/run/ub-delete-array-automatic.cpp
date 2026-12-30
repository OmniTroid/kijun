// expect: undefined
// [expr.delete]/2 (S64): the operand of an array delete expression points to the first element of an automatic array
int main() { int a[2] = {1, 2}; int* p = &a[0]; delete[] p; return 0; }
