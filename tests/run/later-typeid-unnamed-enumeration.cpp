// expect: not in the reference yet
// [dcl.enum]/12, [type.info]/8: the name of the type_info object of an unnamed enumeration of a namespace,
// which has a name for linkage purposes, is not in the reference yet: Clang gives 3$_0, GCC Uej2e0
// (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
enum { e0 } g;
int main() { out(typeid(g).name()); return 0; }
