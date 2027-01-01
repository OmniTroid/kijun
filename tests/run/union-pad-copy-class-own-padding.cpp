// expect: exit 8
// [class.copy.assign]/12, /13 (S88; S81's [I] on the memberwise copy): the copy of a class with a union member: the union's bytes
// are the source's, the class's own padding byte (its empty member `x`'s) keeps the destination's state, zero for static storage
// duration (the source's is zero too, so the compilers' copy of it agrees). Clang 21 and GCC 16 exit 8. Before S88 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { E x; U u; };
A s;
A d;
int main() { s.u.i = 1; s.u.e = E(); d = s; A c = s; return rd(&d.x) + rd(&d.u) + 7 + (rd(&c.u) - 1); }
