// expect: not in the reference yet
// [expr.typeid]/4, [class.local]/1, [type.info]/8: a program with a typeid of a polymorphic glvalue has a
// type_info object for every polymorphic class, so its local polymorphic classes of one name in one
// function stop it (the discriminator, MODEL.md 14), though no typeid names them
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct P { virtual ~P() {} };
void f() { { struct A { virtual void v() {} }; } { struct A { virtual void v() {} }; } }
int main() { P p; P* q = &p; out(typeid(*q).name()); f(); return 0; }
