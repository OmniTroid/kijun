// expect: undefined
// [basic.life]/2, /8, [intro.object]/3, /4 (S69: a stop; S80; MODEL.md 9.1's S80 [I], docs/UNCLEAR.md): the int placed in w.c is nested
// within the array, which provides storage for it, not within its elements, whose lifetimes its reuse of their storage ends: the read
// of w.c[0] accesses an object outside its lifetime (the direction of P1839, not in the draft, would read the int's byte)
#include <new>
struct W { int pad; unsigned char c[4]; };
int main() { W w{}; new (w.c) int(3); return w.c[0] == 3 ? 0 : w.c[3] == 3 ? 0 : 1; }
