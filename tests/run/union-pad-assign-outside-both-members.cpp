// expect: exit 7
// [class.union.general]/5, [basic.start.static]/2 (S87; MODEL.md 9.1's S87 [D]): `g.e` created over `g.c` (byte 0), then `g.p` over
// `g.e`: `p`'s padding byte 1 (its empty member's byte) was outside both `c` and `e`, padding of the union with the zero state of
// static storage, which no object whose lifetime ended occupied: it keeps that state. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { char c; E e; P p; };
static U g;
int main() { g.c = 1; g.e = E(); g.p.c = 5; return rd(&g.p.e) + 7; }
