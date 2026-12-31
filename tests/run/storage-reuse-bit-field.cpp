// expect: exit 0
// [basic.life]/2, [intro.memory]/3 (S74; before, not in the reference yet): a float in the storage of a member that is not a
// bit-field ends it and s; the bit-fields, whose bytes the float does not overlap, are left partly reused; an S created at &s
// transparently replaces s, its bit-fields initialized anew
#include <new>
struct S { int a : 3; int b : 5; int c; };
int main() { S s{1, 2, 3}; float* f = new (&s.c) float(1.5f); int r = *f > 1 ? 0 : 1; new (&s) S{1, 2, 3}; return r + s.a + s.b + s.c - 6; }
