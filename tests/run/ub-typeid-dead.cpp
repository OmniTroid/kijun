// expect: undefined
// [basic.life]/8: a glvalue referring to an object whose lifetime has ended used as the operand of typeid
#include <typeinfo>
struct A { virtual ~A() {} };
int main() { A* p; { A a; p = &a; } typeid(*p); return 0; }
