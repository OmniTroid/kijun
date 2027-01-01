// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [class.copy.ctor]/16, [class.copy.assign]/13 (S87): the implicit copy of a union copies its object representation, so `v`'s and
// `w`'s byte is `u`'s (1); the machine's class prvalue carries cells, not the padding of the source, so the copy's padding is not
// known (MODEL.md 9.1's S81 [D]). Clang 21 and GCC 16 read 1 twice (exit 9)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); U v = u; U w; w = u; return rd(&v) + rd(&w) + 7; }
