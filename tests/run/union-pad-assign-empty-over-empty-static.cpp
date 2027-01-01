// expect: exit 7
// [class.union.general]/5, [basic.start.static]/2, [obj.lifetime]/5 (S87): `w.f = F()` while `w.e` is active creates `w.f` over
// `e`'s byte, padding whose state is zero (static storage duration, S81's [I]): `f`'s byte zero. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct F { };
union W { E e; F f; int i; };
W w;
int main() { w.e = E(); w.f = F(); return rd(&w) + 7; }
