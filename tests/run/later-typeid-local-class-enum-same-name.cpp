// expect: not in the reference yet
// [class.local]/1, [type.info]/8: a local class and a local enumeration of one name in one function: the
// discriminator (5.1.7) is not in the reference yet (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void f() { { enum A { a }; out(typeid(A).name()); } { struct A {}; out(typeid(A).name()); } }
int main() { f(); return 0; }
