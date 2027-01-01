// expect: exit 9
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): direct-initialization and direct-list-initialization from `u`: the same copy
// constructor. Clang 21 and GCC 16 exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); U v(u); U w{u}; return rd(&v) + rd(&w) + 7; }
