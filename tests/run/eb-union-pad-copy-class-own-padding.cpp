// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.copy.assign]/12, [basic.indet]/1 (S88; S81's [I]): the copy of a class with a union member is memberwise, so the class's own
// padding byte (its empty member `x`'s) keeps the automatic destination's erroneous value, though the source's is zero and the union's
// bytes are the source's. Clang 21 and GCC 16 copy the source's bytes (0)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { E x; U u; };
A s;
int main() { s.u.i = 1; s.u.e = E(); A d; d = s; return rd(&d.x) + 7; }
