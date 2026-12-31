// expect: exit 0
// [intro.object]/13, /16 (S80; MODEL.md 9.4's S80 [I]): an int created over two shorts, the elements of an array: the value their
// four bytes represent (little-endian)
#include <new>
int main() { alignas(int) short a[2] = {1, 2}; int* q = static_cast<int*>(operator new(sizeof(int), a)); return *q == 0x20001 ? 0 : 1; }
