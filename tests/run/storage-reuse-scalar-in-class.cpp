// expect: exit 7
// [basic.life]/2, /9, /11 (S69): a float created in the storage of a class object ends its lifetime; an object of the class
// created there again transparently replaces it, so `s` designates it and its destruction at block exit is defined
#include <new>
struct S { int x; int y; };
int main() { S s{1, 2}; float* f = new (&s) float(1.5f); bool ok = *f == 1.5f; new (&s) S{3, 4}; return ok ? s.x + s.y : 0; }
