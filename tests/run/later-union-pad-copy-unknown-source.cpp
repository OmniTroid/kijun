// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [class.copy.ctor]/16 (S88): the source's padding state is not known (a pseudo-destructor call ended `a.k`'s lifetime: S81's `padKnown`,
// the ended-storage question), so the copy's is not known either. Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u; int k; };
int main() { A a; a.u.i = 1; a.u.e = E(); a.k = 2; using I = int; a.k.~I(); U v = a.u; return rd(&v) + 7; }
