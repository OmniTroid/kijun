// expect: exit 3
// [new.delete.array]/1, /9 (S67): an array placement new-expression in storage operator new[] returned, released by operator
// delete[]
#include <new>
int main() { void* p = operator new[](8); int* q = new (p) int[2]{1, 2}; int r = q[0] + q[1]; operator delete[](p); return r; }
