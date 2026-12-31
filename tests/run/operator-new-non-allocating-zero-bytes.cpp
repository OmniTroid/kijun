// expect: exit 0
// [intro.object]/3, /13, /16, [basic.start.static]/2 (S70, S76: a stop at the read; S80; MODEL.md 9.4's S80 [I]): the int created in the
// array of unsigned char with static storage duration has the value of its zero-initialized bytes
#include <new>
struct W { int pad; unsigned char c[4]; };
W w;
int main() { int* p = static_cast<int*>(operator new(sizeof(int), w.c)); return *p; }
