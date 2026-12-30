// expect: not in the reference yet
// [expr.delete]/2, [intro.object]/2 (S68): a delete-expression of a pointer into storage whose objects implicit object creation
// created: whether a placement new-expression's object there is an element of the implicitly created array is that choice's
#include <new>
int main() { void* p = operator new(sizeof(int)); int* q = static_cast<int*>(p); *q = 1; new (p) int(2); delete q; return 0; }
