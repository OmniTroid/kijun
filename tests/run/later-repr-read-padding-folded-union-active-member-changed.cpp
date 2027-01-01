// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [class.union.general]/5, [basic.indet]/1 (S85): a constexpr constructor whose body makes another member of the union active by
// an assignment: the machine does not model the union's bytes after its active member changes (MODEL.md 9.1's S81 [D], a union's
// padding after the machine's own steps), so the folded form gives them as not known (Clang 21 reads 0, GCC 16 the old member's 1)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U(int) : i(1) { e = E(); } };
int main() { constexpr U u(0); return rd(&u) + 7; }
