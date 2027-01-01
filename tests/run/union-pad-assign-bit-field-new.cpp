// expect: exit 10
// [class.union.general]/5, [class.bit]/1, [obj.lifetime]/5 (S87): `u.b` created over `u.i` (0xFF): its bit-field `a` then holds 2 in
// bits 0 to 2 of byte 0, whose other bits, padding of `B`, are `i`'s (all ones): the byte reads 0xFA. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct B { unsigned char a : 3; };
union U { int i; B b; };
int main() { U u; u.i = 0xFF; u.b.a = 2; return rd(&u) - 240; }
