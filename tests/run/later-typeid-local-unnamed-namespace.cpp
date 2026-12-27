// expect: not in the reference yet
// [basic.link]/4, [class.local]/1, [type.info]/8: the name of the type_info object of a local class of a
// function of an unnamed namespace is not in the reference yet: GCC puts L before the function's name
// (ZN12_GLOBAL__N_1L1fEvE1A), Clang does not (ZN12_GLOBAL__N_11fEvE1A), with static too (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
namespace { void f() { struct A {}; out(typeid(A).name()); } static void g() { struct A {}; out(typeid(A).name()); } }
int main() { f(); g(); return 0; }
