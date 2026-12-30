// expect: exit 0
// [expr.delete]/2, [intro.object]/2, [basic.life]/9, /10 (S71; before, a stop): an int written through an int* converted before
// any object was there (implicit object creation's choice: int[1]), a placement new-expression of an int at the start (the
// array's first element, or the single int it transparently replaces under the other member of K), then a delete-expression of
// the old pointer: under every member of K it points to the object the placement new-expression created (reading (a) of
// docs/UNCLEAR.md's [expr.delete]/2 entry), and operator delete(void*, std::size_t) gets the block's start and sizeof(int), the
// size requested (MODEL.md 9.4's S71 [I])
#include <new>
int main() { void* p = operator new(sizeof(int)); int* q = static_cast<int*>(p); *q = 1; new (p) int(2); delete q; return 0; }
