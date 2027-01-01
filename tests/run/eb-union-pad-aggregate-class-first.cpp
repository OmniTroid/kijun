// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/6 (S87): the first member `p`, an aggregate with padding, copy-initialized from {}: its members from {}, its
// padding byte (its empty member's) the erroneous value of automatic storage. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { P p; int i; };
int main() { U u{}; return rd(&u.p.e) + 7; }
