// expect: exit 4
// [new.delete.single]/6 (S67): the storage operator new(std::size_t, const std::nothrow_t&) returned, as if obtained from
// operator new(std::size_t), holds the object a placement new-expression creates and is released by operator delete(void*)
#include <new>
int main() { void* p = operator new(sizeof(int), std::nothrow); int* q = new (p) int(4); int r = *q; operator delete(p); return r; }
