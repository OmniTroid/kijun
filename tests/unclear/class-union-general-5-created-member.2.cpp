// [class.union.general]/5, [obj.lifetime]/5 (S87): a class member with padding created over an int by an assignment to one of its members.
// Same commands. Clang 21.1.8 and GCC 16.2.0: exit 9 at -O0 and -O2, no sanitizer report (P's padding byte 1 keeps i's byte 1, 2).
// kijun: exit 9 (tests/run/union-pad-assign-class-over-int.cpp).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct P { char c; E e; short s; };
union U { int i; P p; };
int main() { U u; u.i = 0x0201; u.p.c = 5; return rd(&u.p.e) + 7; }
