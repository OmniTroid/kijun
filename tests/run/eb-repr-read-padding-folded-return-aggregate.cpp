// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/4, [basic.indet]/1, [dcl.constexpr]/4 (S81's [I], S85): `return S{{}, 2};` aggregate-initializes the result
// object, the automatic constexpr variable's, which initializes no padding: the empty member's byte keeps the erroneous value of
// automatic storage (GCC 16 -O0 reads the stack's byte)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { E e; int k; };
constexpr S f() { return S{{}, 2}; }
int main() { constexpr S s = f(); return rd(&s) == 0 ? 7 : 8; }
