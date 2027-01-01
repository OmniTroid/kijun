// expect: exit 8
// [class.union.general]/5 (S87): S(`v.u.e`) holds `v.u` and `v.u.e`, created outermost first: `v.u` over `v.l`'s bytes (a union
// no member of which is active: all its bytes padding bits, each `l`'s byte), then `v.u.e` over `v.u`'s first byte, 1. Before
// S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
union V { U u; long l; };
int main() { V v; v.l = 1; v.u.e = E(); return rd(&v) + 7; }
