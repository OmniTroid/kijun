// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): a source a placement new-expression created in an array of unsigned char (a
// region allocation with a padding state of its own, S84). Clang 21 and GCC 16 exit 8
#include <new>
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { alignas(int) unsigned char buf[8]; U* p = new (buf) U; p->i = 1; p->e = E(); U v = *p; return rd(&v) + 7; }
