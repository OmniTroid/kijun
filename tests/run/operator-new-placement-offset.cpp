// expect: exit 0
// [intro.object]/14, /16, [expr.add]/4, [basic.life]/2 (S69; before, not in the reference yet): arithmetic on a pointer to char into
// storage operator new returned, which implicit object creation's choice makes a char array's, and an int created at an offset in
// it, ending the lifetimes of the array and of the elements it overlaps
#include <new>
int main() { void* p = operator new(8); int* q = new (static_cast<char*>(p) + 4) int(1); int r = *q; operator delete(p); return r - 1; }
