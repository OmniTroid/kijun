// expect: exit 9
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): a union member at a nonzero offset of its class: its bytes by their offsets
// from the class object's first byte. Clang 21 and GCC 16 exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { int k; U u; };
struct C { char c; U u; };
int main() { A a; a.u.i = 1; a.u.e = E(); a.k = 2; A b = a; C c; c.u.i = 1; c.u.e = E(); c.c = 0; C d = c; return rd(&b.u) + rd(&d.u) + 7; }
