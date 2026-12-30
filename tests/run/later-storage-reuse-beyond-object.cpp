// expect: not in the reference yet
// [basic.life]/2 (S69): a placement new-expression whose object, a double, extends beyond the storage of the int its placement
// argument points to; the draft names no rule (as S67's object larger than the storage, docs/UNCLEAR.md)
#include <new>
struct P { int a; int b; int c; };
int main() { P p{1, 2, 3}; double* d = new (&p.c) double(1.0); return *d > 0 ? 0 : 1; }
