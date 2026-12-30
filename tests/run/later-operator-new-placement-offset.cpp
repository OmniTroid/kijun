// expect: not in the reference yet
// [intro.object]/14, /16, [expr.add]/4 (S68): arithmetic on a pointer to char into storage operator new returned, which implicit
// object creation's choice makes a char array's, to create an int at an offset in it: an object of another type in an object's
// storage, not in the reference yet
#include <new>
int main() { void* p = operator new(8); int* q = new (static_cast<char*>(p) + 4) int(1); int r = *q; operator delete(p); return r - 1; }
