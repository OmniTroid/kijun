// expect: not in the reference yet
// [class.local]/1, [type.info]/8: a local class of a member function of a local class whose function declares
// another local class of its name: the encoding of the member function has the discriminator
// (ZZ1fvEN1A1gE_0vE1B), not in the reference yet (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void f() { { struct A { void g() { struct B {}; out(typeid(B).name()); } }; A().g(); }
           { struct A { void g() { struct B {}; out(typeid(B).name()); } }; A().g(); } }
int main() { f(); return 0; }
