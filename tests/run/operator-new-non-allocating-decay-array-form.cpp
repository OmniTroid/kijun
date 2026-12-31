// expect: exit 0
// [conv.array]/1, [intro.object]/13, /16 (S74): the region of operator new[](std::size_t, void*) for two objects of type int[2]: the
// maximal array of int[2] there, so pa[1] designates its second element
#include <new>
using A = int[2];
struct W { int pad; unsigned char c[16]; };
int main() { W w; A* pa = static_cast<A*>(operator new[](2 * sizeof(A), w.c)); int* e = *pa; int* f = pa[1]; f[1] = 7; e[0] = 1; return f[1] + e[0] - 8; }
