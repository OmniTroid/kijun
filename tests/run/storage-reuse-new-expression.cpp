// expect: exit 2
// [basic.life]/2, /9 (S69): an int created in the storage of the long a non-placement new-expression created, and a long there
// again, which transparently replaces the first, so the delete-expression of the original pointer is defined
#include <new>
int main() { long* p = new long(1); int* q = new (p) int(2); int r = *q; new (p) long(3); delete p; return r; }
