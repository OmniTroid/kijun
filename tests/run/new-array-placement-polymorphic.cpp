// expect: exit 42
// [basic.life]/10, [class.virtual]/2 (S66): the elements an array placement new-expression creates in place of an array of a
// polymorphic class get their records of the dynamic type; a virtual call through the result, through the old array's name and
// through a pointer to its element formed before the new-expression calls the new elements' final overrider
#include <new>
struct B { virtual int f() { return 1; } };
struct S : B { int v; S() : v(0) {} S(int x) : v(x) {} int f() override { return 10 + v; } };
int main() { S buf[2]; B* q = &buf[1]; S* p = new (buf) S[2]{S(3), S(4)}; return p[1].f() + buf[1].f() + q->f(); }
