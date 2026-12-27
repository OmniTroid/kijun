// expect: not in the reference yet
// [class.local]/1, [type.info]/8: the name of the type_info object of an unnamed local enumeration is not in
// the reference yet: Clang gives Z1fvE3$_0, GCC Z1fvEUt_ (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void f() { enum { q } z = q; out(typeid(z).name()); }
int main() { f(); return 0; }
