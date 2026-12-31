// expect: exit 0
// [conv.array]/1, [expr.static.cast]/12, [basic.compound]/5 (S74): the argument points to a standard-layout object whose first member
// is of type int[2], pointer-interconvertible with it, so the empty set gives the conversion defined behavior: the result points to
// s.a's first element
#include <new>
using A = int[2];
struct S { int a[2]; int b; };
int main() { S s{{1, 2}, 3}; A* pa = static_cast<A*>(operator new(sizeof(A), &s)); int* e = *pa; return e == s.a && e[1] == 2 ? 0 : 1; }
