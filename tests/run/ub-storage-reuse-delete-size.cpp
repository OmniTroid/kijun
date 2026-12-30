// expect: undefined
// [new.delete.single]/11 (S69): the delete-expression of the int a placement new-expression created in the storage of a long a
// non-placement new-expression obtained calls operator delete(void*, std::size_t) with the int's size, not the size the
// allocation function was passed, under either reading of [expr.delete]/2 (docs/UNCLEAR.md)
#include <new>
int main() { long* p = new long(1); int* q = new (p) int(2); int r = *q; delete q; return r; }
