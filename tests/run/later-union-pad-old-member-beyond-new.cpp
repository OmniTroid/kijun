// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [class.union.general]/5, [basic.life]/2 (S87): `u.e` created over `u.i` covers byte 0 only; bytes 1 to 3 were `i`'s, an object whose
// lifetime ended (docs/UNCLEAR.md's ended-storage entry, not decided): not known. `u.p` created over them then has byte 1 (its
// padding, its empty member's byte) from that storage, and its read stops. Clang 21 and GCC 16 read `i`'s byte 1, 2
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { int i; E e; P p; };
int main() { U u; u.i = 0x0201; u.e = E(); u.p.c = 5; return rd(&u.p.e) + 7; }
