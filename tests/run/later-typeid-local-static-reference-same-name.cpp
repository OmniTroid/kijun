// expect: not in the reference yet
// [class.local]/1, [stmt.dcl]/3, [type.info]/8: a block variable of reference type with static storage duration and a local
// class of one name in one function: Clang counts the variable for the discriminator (Z1fvE1A_0), as the
// Itanium ABI says (5.1.9), GCC does not (Z1fvE1A); not in the reference yet (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
void f() { static const int& A = 0; (void)A; { struct A {}; out(typeid(A).name()); } }
int main() { f(); return 0; }
