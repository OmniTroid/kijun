// expect: exit 32
// [intro.object]/13, /16, [obj.lifetime]/5 (S81; MODEL.md 9.4's S81 [I], reading (a); before S81 a stop): a P created over an
// int holding 0x00030002 gets each member the value of its bytes, a = 2 and b = 3 little-endian (DESIGN.md component 1)
#include <new>
struct P { short a; short b; };
int main() { int i = 0x00030002; P* p = static_cast<P*>(operator new(sizeof(P), &i)); return p->a + 10 * p->b; }
