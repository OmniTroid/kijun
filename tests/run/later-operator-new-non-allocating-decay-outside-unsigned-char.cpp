// expect: not in the reference yet
// [conv.array]/1, [intro.object]/16 (S74): the argument points to x[0][0], no object of a type similar to int[2] pointer-interconvertible
// with it, so the conversion needs objects implicit object creation would create in x's storage, which is no array of unsigned char:
// S70's stop
#include <new>
using A = int[2];
int main() { A x[1] = {{1, 2}}; A* pa = static_cast<A*>(operator new(sizeof(A), &x[0][0])); int* e = *pa; return e != nullptr ? 0 : 1; }
