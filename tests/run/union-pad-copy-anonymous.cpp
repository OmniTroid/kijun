// expect: exit 9
// [class.union.anon]/1: an anonymous union member copied and assigned by its class's implicit copy functions. Clang 21 and GCC 16
// exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { union { E e; int i; }; int k; };
int main() { A a; a.i = 1; a.e = E(); a.k = 2; A b = a; A c{}; c = a; return rd(&b) + rd(&c) + 7; }
