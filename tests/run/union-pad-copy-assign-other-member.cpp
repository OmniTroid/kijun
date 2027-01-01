// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): an assignment to `w`, whose member `i` is active, from `u`, whose `e` is:
// `w`'s byte is `u`'s, 1, not `w.i`'s 3. Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); U w{.i = 3}; w = u; return rd(&w) + 7; }
