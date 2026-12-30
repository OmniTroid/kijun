// expect: exit 3
// [expr.delete]/2 (S69, reading (a) of docs/UNCLEAR.md's entry): a delete-expression of the object of another type a placement
// new-expression created in the storage a non-placement new-expression obtained, of the same size ([new.delete.single]/11)
#include <new>
struct L2 { int a; int b; };
int main() { long* p = new long(1); L2* q = new (p) L2{1, 2}; int r = q->a + q->b; delete q; return r; }
