// expect: not in the reference yet
// [class.local]/1, [type.info]/8: the name of the type_info object of a local class of a destructor is not
// in the reference yet: Clang encodes the destructor as D1, GCC as D4 (MODEL.md 14)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { ~S() { struct A {}; out(typeid(A).name()); } };
int main() { S s; return 0; }
