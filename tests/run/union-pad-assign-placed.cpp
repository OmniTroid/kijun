// expect: exit 8
// [class.union.general]/5, [obj.lifetime]/5 (S87): a union a placement new-expression created in an array of unsigned char (a
// region allocation with a padding state of its own, S84): `p->e` created over `p->i`'s byte 0, 1. Before S87 a stop
#include <new>
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { alignas(int) unsigned char buf[8]; U* p = new (buf) U; p->i = 1; p->e = E(); return rd(p) + 7; }
