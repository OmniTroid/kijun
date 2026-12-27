// expect: not in the reference yet
// [basic.link]/4, [type.info]/8: the name of the type_info object of an unnamed member class of a class of an
// unnamed namespace is not in the reference yet: Clang gives N12_GLOBAL__N_11X3$_0E, GCC
// N12_GLOBAL__N_11XUt_E (MODEL.md 14); so is one of a class of a namespace within an unnamed one
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
namespace { struct X { struct { int a; } m; }; namespace K { struct Z { enum { e } k; }; } }
int main() { X x{}; out(typeid(x.m).name()); K::Z z{}; out(typeid(z.k).name()); return 0; }
