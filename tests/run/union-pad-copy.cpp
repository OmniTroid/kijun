// expect: exit 9
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88; MODEL.md 9.1's S88 [D]): the implicit copy of a union copies its object
// representation, so `v`'s and `w`'s byte is `u`'s, the byte `e` was created over (1, S87): the class prvalue carries the padding states
// of the union's bytes (`unionPads`) and the destination takes them. Clang 21 and GCC 16 read 1 twice (exit 9). Before S88 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); U v = u; U w; w = u; return rd(&v) + rd(&w) + 7; }
