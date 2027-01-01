// expect: exit 8
// [class.copy.assign]/13's "If the source and destination of the assignment are not the same object": `u = u` copies the object
// representation onto itself, which changes nothing. Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); u = u; return rd(&u) + 7; }
