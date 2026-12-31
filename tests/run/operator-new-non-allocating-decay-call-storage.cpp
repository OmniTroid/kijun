// expect: exit 0
// [conv.array]/1, [new.delete.placement]/2 (S74): the argument is the start of storage an allocation function call returned holding no
// object, so the empty set leaves the conversion to that storage's own choice (S73's case (a): the maximal array of int[2])
#include <new>
using A = int[2];
int main() { void* m = operator new(sizeof(A)); A* pa = static_cast<A*>(operator new(sizeof(A), m)); int* e = *pa; e[1] = 2; int r = e[1]; operator delete(m); return r - 2; }
