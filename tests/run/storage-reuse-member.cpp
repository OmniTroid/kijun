// expect: exit 6
// [basic.life]/2, [intro.object]/2 (S69): a float created in the storage of the member `p.b` ends the lifetimes of `p.b` and of
// `p`, the float not nested within them; a P created at `&p` transparently replaces `p`
#include <new>
struct P { int a; int b; };
int main() { P p{1, 2}; float* f = new (&p.b) float(2.5f); int r = *f > 2; new (&p) P{5, 6}; return r + p.a; }
