// expect: exit 0
// [intro.object]/3, /13, /16 (S80; MODEL.md 9.4's S80 [I]): an int created in an array of unsigned char with static storage
// duration that provides storage for it: the value its elements' bytes represent
#include <new>
struct W { int pad; unsigned char c[4]; };
W w = {0, {1, 2, 0, 0}};
int main() { int* p = static_cast<int*>(operator new(sizeof(int), w.c)); return *p == 0x201 ? 0 : 1; }
