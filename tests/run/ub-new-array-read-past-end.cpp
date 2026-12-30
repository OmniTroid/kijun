// expect: undefined
// [expr.add]/4, [expr.unary.op]/1 (S64): a read through a pointer past the end of the array object
int main() { int* p = new int[2]{1, 2}; int v = p[2]; delete[] p; return v; }
