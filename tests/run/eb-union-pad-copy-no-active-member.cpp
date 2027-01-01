// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.copy.ctor]/16, [basic.indet]/1 (S88): the copy of an automatic union without an active member copies its bytes, erroneous
// values, so `v`'s byte is erroneous. Clang 21 reads 63 at -O0 (exit 70), 0 at -O2; GCC 16 reads 0
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; U v = u; return rd(&v) + 7; }
