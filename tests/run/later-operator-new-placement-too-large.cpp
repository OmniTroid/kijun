// expect: not in the reference yet
// [basic.stc.dynamic.allocation]/2 (S67): a placement new-expression of an object larger than the storage operator new returned
#include <new>
int main() { void* p = operator new(2); long* q = new (p) long(1); long r = *q; operator delete(p); return static_cast<int>(r) - 1; }
