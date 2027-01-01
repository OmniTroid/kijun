// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.union.general]/5, [basic.indet]/1 (S87): `u.e` created over `u.b`'s byte, whose bits 0 to 2 hold 5 and whose other bits,
// padding of automatic storage, are erroneous: the byte erroneous ([basic.indet]/1's order, S81's [I]). Clang 21 at -O0 reads 68
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct B { unsigned a : 3; };
union U { B b; E e; };
int main() { U u; u.b.a = 5; u.e = E(); return rd(&u) + 7; }
