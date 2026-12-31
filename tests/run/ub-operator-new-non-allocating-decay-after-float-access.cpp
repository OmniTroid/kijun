// expect: undefined
// [conv.array]/1, [expr.static.cast]/12 (S70's empty set, S74's test): the float access chose the empty set (f is type-accessible
// through float), so the pointer is the argument; the conversion from void* to int(*)[1] finds no object of a type similar to int[1]
// pointer-interconvertible with f, and the glvalue designates f, which is no such object
#include <new>
using A = int[1];
int main() { float f = 1; void* v = operator new(sizeof(float), &f); float g = *static_cast<float*>(v); int* e = *static_cast<A*>(v); return g > 0 && e != nullptr; }
