// expect: exit 0
// [conv.array]/1, [intro.object]/2, /13, /16 (S76; S74 stopped): the argument points to x[0][0], no object of a type similar to int[2]
// pointer-interconvertible with it, so the conversion needs an int[2] implicit object creation creates in x's storage: x[0], of that
// type and exactly its storage, x within its lifetime, is what it becomes ([intro.object]/2), so x keeps its lifetime; the elements'
// values would come from the bytes, which nothing reads
#include <new>
using A = int[2];
int main() { A x[1] = {{1, 2}}; A* pa = static_cast<A*>(operator new(sizeof(A), &x[0][0])); int* e = *pa; return e != nullptr ? 0 : 1; }
