// expect: exit 10
// [class.union.general]/5 (S87): `v.u.e` over `v.l`'s byte 0 (2), then `v.u.i = 3` (`u.i` created over `e`, its value 3 written),
// then `v.u.e` again over `i`'s byte 0, 3. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
union V { U u; long l; };
int main() { static V v; v.l = 0x0102; v.u.e = E(); v.u.i = 3; v.u.e = E(); return rd(&v) + 7; }
