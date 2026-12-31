// expect: exit 0
// [conv.array]/1, [intro.object]/13, /14 (S73): an array-to-pointer conversion of a glvalue of type int[2] designating the start
// of storage operator new returned, holding no object: implicit object creation's choice for int[2] (the maximal array of int[2]),
// the result a pointer to the first element of its first element
#include <new>
using A = int[2];
int main() { A* pa = static_cast<A*>(operator new(2 * sizeof(int))); int* e = *pa; e[1] = 2; int r = e[1]; operator delete(pa); return r - 2; }
