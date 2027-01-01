// expect: exit 9
// [class.union.general]/5, [obj.lifetime]/5 (S87): `u.p.c = 5` creates `u.p` over `u.i`'s bytes; `P`'s padding byte 1 (the byte of
// its empty member `e`) is `i`'s byte 1, 2, and the assignment to `c` writes byte 0 only. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { int i; P p; };
int main() { U u; u.i = 0x0201; u.p.c = 5; return rd(&u.p.e) + 7; }
