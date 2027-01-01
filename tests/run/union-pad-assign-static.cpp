// expect: exit 8
// [class.union.general]/5, [obj.lifetime]/5 (S87): a union with static storage duration, its active member changed from `i` to
// `e` by an assignment: `e`'s byte is `i`'s byte 0, 1 (not the zero of the static storage). Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
static U g;
int main() { g.i = 1; g.e = E(); return rd(&g) + 7; }
