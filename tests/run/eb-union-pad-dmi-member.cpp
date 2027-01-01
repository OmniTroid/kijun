// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/6 (S87): `U u{}` initializes the variant member with a default member initializer, `p` (the machine's zero step's
// first member replaced with no change of the padding state): its padding byte erroneous. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { int i; P p = {1, {}, 2}; };
int main() { U u{}; return rd(&u.p.e) + 7; }
