// expect: exit 0
// [intro.object]/13, /16 (S80; MODEL.md 9.4's S80 [I]): an int created over the first 4 bytes of a double: the low half of 1.0's
// binary64 encoding, 0 (little-endian)
#include <new>
int main() { double d = 1.0; int* p = static_cast<int*>(operator new(sizeof(int), &d)); return *p == 0 ? 0 : 1; }
