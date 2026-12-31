// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [intro.object]/13, [obj.lifetime]/5, [basic.indet]/1 (S81; MODEL.md 9.4's S81 [I], reading (a); before S81 a stop): an int created
// over an automatic S's first member (1) and its three bytes of padding, which keep the erroneous values the storage had when it
// was obtained; the int's value representation has erroneous bits, so its value is erroneous and its read erroneous behavior.
// GCC 16 -O0 returns 1, Clang 21 and GCC 16 -O2 0.
#include <new>
struct S { char a; int b; };
int main() { S s{1, 2}; int* p = static_cast<int*>(operator new(sizeof(int), &s)); return *p == 1 ? 0 : 1; }
