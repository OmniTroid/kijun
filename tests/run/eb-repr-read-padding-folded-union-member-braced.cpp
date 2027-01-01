// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.list]/3.4, [dcl.init.aggr]/4, [basic.indet]/1 (S81's [I], S85): `e{}` aggregate-initializes the union's empty member,
// which initializes no padding: the automatic constexpr object's byte stays erroneous (GCC 16 -O0 reads the stack's byte)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U() : e{} {} };
struct W { U u; };
int main() { constexpr W w{}; return rd(&w) + 7; }
