// [class.union.general]/5, [class.copy.assign]/12 (S87): the member created by a trivial memberwise copy assignment `u.p = P{...}`: the
// created P's padding byte is i's byte 1, then the memberwise copy (S81's [I], docs/UNCLEAR.md's [class.copy.assign]/12 entry) leaves it.
// Same commands. Clang 21.1.8: exit 134 at -O0 (the temporary's stack byte copied), 9 at -O2. GCC 16.2.0: exit 9 at -O0, 7 at -O2. No
// sanitizer report. kijun: exit 9. The compilers disagree with each other: no tests/run program.
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { int i; P p; };
int main() { U u; u.i = 0x0201; u.p = P{5, {}, 6}; return rd(&u.p.e) + 7; }
