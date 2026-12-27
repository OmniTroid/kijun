// expect: not in the reference yet
// [dcl.link]/5, [class.local]/1, [type.info]/8: a static function declared in a linkage-specification has
// no language linkage; the name of the type_info object of its local class is not in the reference yet:
// Clang gives ZL1fvE1A, GCC (which gives it C language linkage, catalogue c-linkage-internal-static)
// Z1fE1A (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
extern "C" { static void f() { struct A {}; out(typeid(A).name()); } }
int main() { f(); return 0; }
