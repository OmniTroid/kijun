// expect: undefined
// [expr.delete]/2 (S67): an array delete expression of the pointer an array placement new-expression gave, whose allocation
// function is a non-allocating form
#include <new>
int main() { void* p = operator new(8); int* q = new (p) int[2]{1, 2}; delete[] q; return 0; }
