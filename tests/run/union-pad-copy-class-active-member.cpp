// expect: exit 9
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): a source whose active member is a class with a padding byte (its empty
// member's, created over `i`'s byte 1, 2, S87): the copy's padding byte is the source's. Clang 21 and GCC 16 exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct P { char c; E e; short s; };
union U2 { int i; P p; };
int main() { U2 u; u.i = 0x0201; u.p.c = 5; U2 v = u; return rd(&v.p.e) + 7; }
