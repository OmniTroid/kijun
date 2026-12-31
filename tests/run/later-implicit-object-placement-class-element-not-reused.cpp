// expect: not in the reference yet
// [basic.life]/2 (S73): a float placed in the storage of the second element of the array S71 made the object of class type placed
// first at the start of storage operator new returned the first element of ends that element's lifetime and the array's; whether
// the third element, whose storage was not reused, is still within its lifetime is S69's undecided question (docs/UNCLEAR.md)
#include <new>
struct X { int a; int b; };
int main() { void* p = operator new(4 * sizeof(X)); X* x = new (p) X{1, 2}; X* z = x + 2; z->a = 2; new (x + 1) float(1.5f); int r = z->a; operator delete(p); return r - 2; }
