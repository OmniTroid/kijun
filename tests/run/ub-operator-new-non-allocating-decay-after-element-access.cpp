// expect: undefined
// [conv.array]/1, [expr.static.cast]/12, [basic.compound]/5 (S70's empty set, S74's test): the int access chose the empty set (the
// argument points to x[0]); x is not pointer-interconvertible with its first element, so the glvalue of type int[2] designates x[0], no
// object of a type similar to int[2]; a set creating objects in x's storage gives the pointer to the int the access needs, which no
// conversion takes to an array either
#include <new>
using A = int[2];
int main() { A x = {1, 2}; void* v = operator new(sizeof(A), &x[0]); int g = *static_cast<int*>(v); int* e = *static_cast<A*>(v); return g == 1 && e != nullptr ? 0 : 1; }
