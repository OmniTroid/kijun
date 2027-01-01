// expect: exit 12
// [class.union.general]/5, [class.bit]/1, [obj.lifetime]/5 (S87): `g.e` created over `g.b`, whose bit-field `a : 3` holds 5 in the
// low bits of byte 0 and whose other bits are padding, zero in static storage: `e`'s byte is 5. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct B { unsigned a : 3; };
union U { B b; E e; };
static U g;
int main() { g.b.a = 5; g.e = E(); return rd(&g) + 7; }
