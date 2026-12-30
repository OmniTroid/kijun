// expect: undefined
// [new.delete.single]/11 (S71): the int a placement new-expression created at the start of storage requested for two ints, deleted
// through a pointer converted before: operator delete(void*, std::size_t) gets sizeof(int), not the size requested, under every
// choice of implicitly created objects
#include <new>
int main() { void* p = operator new(2 * sizeof(int)); int* q = static_cast<int*>(p); *q = 1; new (p) int(2); delete q; return 0; }
