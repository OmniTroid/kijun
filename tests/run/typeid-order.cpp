// expect: exit 0
// expect rtl: exit 0
// [over.match.oper]/2: the operands of == by type_info::operator== are sequenced as for the built-in
// operator, unsequenced ([intro.execution]/10): both evaluated, in the policy's order
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct A { virtual ~A() {} }; struct B : A {};
B b;
A& f(char c) { putchar(c); return b; }
int main() { bool e = typeid(f('x')) == typeid(f('y')); putchar('\n'); bool n = typeid(f('x')) != typeid(f('y')); putchar('\n'); return e && !n ? 0 : 1; }
