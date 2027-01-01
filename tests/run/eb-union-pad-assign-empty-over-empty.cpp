// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.union.general]/5 (S87): `w.f` created over `w.e`'s byte, padding with the erroneous value of automatic storage
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct F { };
union W { E e; F f; int i; };
int main() { W w; w.e = E(); w.f = F(); return rd(&w) + 7; }
