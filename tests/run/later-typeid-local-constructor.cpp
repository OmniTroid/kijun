// expect: not in the reference yet
// [class.local]/1, [type.info]/8: the name of the type_info object of a local class of a constructor is
// not in the reference yet: Clang encodes the constructor as C1, GCC as C4 (ZN1SC1EvE1A against ZN1SC4EvE1A;
// MODEL.md 14); so is one of a local class's constructor
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct S { S() { struct A {}; out(typeid(A).name()); } };
void f() { struct L { L() { struct B {}; out(typeid(B).name()); } }; L l; }
int main() { S s; f(); return 0; }
