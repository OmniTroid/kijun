// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [class.copy.ctor]/16, [class.copy.assign]/13 (S87): the copy of a static union without an active member (its bytes zero) into `v` and
// `w`: not known after the copy. Clang 21 and GCC 16 exit 7
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
U g;
int main() { U v = g; U w{.i = 3}; w = g; return rd(&v) + rd(&w) + 7; }
