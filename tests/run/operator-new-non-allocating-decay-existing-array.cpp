// expect: exit 0
// [conv.array]/1, [new.delete.placement]/2, [expr.static.cast]/12 (S74): the argument points to an array of type int[2], so the empty
// set gives the conversion defined behavior: the result points to x's first element, and nothing is created
#include <new>
using A = int[2];
int main() { A x = {1, 2}; A* pa = static_cast<A*>(operator new(sizeof(A), &x)); int* e = *pa; e[1] = 5; return e == x && x[1] == 5 ? 0 : 1; }
