// expect: not in the reference yet
// [class.local]/1, [type.info]/8: the name of the type_info object of a local class whose function declares
// another local class of its name is not in the reference yet: the Itanium discriminator (5.1.7, 5.1.9)
// is given by GCC in lexical order and by Clang in the order it mangles the entities, so here Clang
// gives Z1fvE1A and GCC Z1fvE1A_0 (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void f() { { struct A {}; } { struct A {}; out(typeid(A).name()); } }
int main() { f(); return 0; }
