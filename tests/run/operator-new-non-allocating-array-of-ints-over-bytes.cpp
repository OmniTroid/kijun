// expect: exit 0
// [intro.object]/3, /13, /14, /16 (S80): pointer arithmetic on the result chooses the maximal array of int in the array of unsigned
// char providing storage, each element the value of its bytes
#include <new>
struct W { int pad; unsigned char c[8]; };
W w = {0, {5, 0, 0, 0, 7, 0, 0, 0}};
int main() { int* p = static_cast<int*>(operator new(2 * sizeof(int), w.c)); return p[1] == 7 && p[0] == 5 ? 0 : 1; }
