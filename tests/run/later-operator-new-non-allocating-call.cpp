// expect: not in the reference yet
// [intro.object]/16, [new.delete.placement]/2 (S67): an explicit call of the non-allocating form operator new(std::size_t,
// void*), whose invocation implicitly creates objects in the storage it returns
#include <new>
int main() { int x = 1; void* p = operator new(sizeof(int), &x); return p == &x ? 0 : 1; }
