// expect: not in the reference yet
// [basic.life]/2, [intro.object]/2 (S69, docs/UNCLEAR.md): a float created in the storage of `p.b` ends the lifetime of `p`, whose
// storage it partly reuses; whether `p.a`, whose own storage is not reused, is still within its lifetime is unclear
#include <new>
struct P { int a; int b; };
int main() { P p{1, 2}; new (&p.b) float(1); int r = p.a; new (&p) P{1, 2}; return r - 1; }
