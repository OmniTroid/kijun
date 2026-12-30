// expect: not in the reference yet
// [intro.object]/14, /16, [expr.add]/4 (S67): arithmetic on a pointer into storage operator new returned that holds no object, to
// create an object at an offset
#include <new>
int main() { void* p = operator new(8); int* q = new (static_cast<char*>(p) + 4) int(1); int r = *q; operator delete(p); return r - 1; }
