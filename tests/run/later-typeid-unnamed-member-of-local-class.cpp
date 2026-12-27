// expect: not in the reference yet
// [class.local]/1, [type.info]/8: the name of the type_info object of an unnamed member class of a local
// class is not in the reference yet: Clang gives Z1fvEN1A3$_0E, GCC Z1fvEN1AUt_E (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void f() { struct A { struct { int a; } m; }; A a{}; out(typeid(a.m).name()); }
int main() { f(); return 0; }
