// expect: exit 8
// [class.union.general]/5, [dcl.init.aggr]/5, [obj.lifetime]/5 (S87): after `U u{.i = 1}` (the member initialized is `i`, the
// machine's zero step's first member replaced with no change of the padding state), `u.e = E()` creates `u.e` over `u.i`'s
// bytes: its byte is byte 0 of the value 1. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u{.i = 1}; u.e = E(); return rd(&u) + 7; }
