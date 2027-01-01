// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [class.copy.ctor]/15, /16, [class.copy.assign]/12, /13 (S87): a class with a union member copied memberwise, the union by its
// object representation: not known after the copy. Clang 21 and GCC 16 exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u; int k; };
int main() { A a; a.u.i = 1; a.u.e = E(); a.k = 2; A b = a; A c{}; c = a; return rd(&b) + rd(&c) + 7; }
