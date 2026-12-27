// expect: exit 0
// [class.local]/1, [type.info]/8: a local class whose function declares no other local class,
// enumeration or block variable with static storage duration of its name has no discriminator (Itanium
// 5.1.7): beside a class of another name, an enumerator, a type alias, a typedef, a variable without
// static storage duration, a parameter, a block-scope function declaration and a member of a static
// anonymous union of its name, a member class of another local class of its name, and a local class of
// that name of another function, of an overload and of a member function of a local class (its own
// function); a static variable of the name declared in another function
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void ab() { struct A {}; struct B {}; out(typeid(A).name()); out(typeid(B).name()); }
void en() { { enum { A }; (void)A; } { struct A {}; out(typeid(A).name()); } }
void al() { { using A = int; } { typedef int A; } { struct A {}; out(typeid(A).name()); } }
void va() { int A = 0; (void)A; { struct A {}; out(typeid(A).name()); } }
void pa(int A) { (void)A; { struct A {}; out(typeid(A).name()); } }
void fd() { { void A(); } { struct A {}; out(typeid(A).name()); } }
void au() { static union { int A; }; (void)A; { struct A {}; out(typeid(A).name()); } }
void mem() { { struct B { struct A {}; }; out(typeid(B::A).name()); } { struct A {}; out(typeid(A).name()); } }
void inner() { struct B { void g() { struct A {}; out(typeid(A).name()); } }; struct A {}; out(typeid(A).name()); B().g(); }
void sv() { static int A = 0; (void)A; }
void other() { struct A {}; out(typeid(A).name()); }
void other(int) { struct A {}; out(typeid(A).name()); }
int main() { ab(); en(); al(); va(); pa(0); fd(); au(); mem(); inner(); sv(); other(); other(0); return 0; }
