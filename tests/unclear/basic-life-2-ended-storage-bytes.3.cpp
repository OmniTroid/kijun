// [basic.life]/2, [class.union.general]/5 (S87): the union's bytes the old member held and the new one does not cover: `u.e` created
// over `u.i` covers byte 0; `u.p` created next has its padding byte 1 over `i`'s byte 1, storage of an object whose lifetime ended.
// clang++|g++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?   (and -fsanitize=address,undefined through asan-run)
// Clang 21.1.8 and GCC 16.2.0: exit 9 at -O0 and -O2 (the byte keeps i's 2), no sanitizer report.
// kijun: not decided, a stop (tests/run/later-union-pad-old-member-beyond-new.cpp).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { int i; E e; P p; };
int main() { U u; u.i = 0x0201; u.e = E(); u.p.c = 5; return rd(&u.p.e) + 7; }
