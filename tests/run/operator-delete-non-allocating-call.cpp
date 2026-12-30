// expect: exit 0
// [new.delete.placement]/7, /10 (S67): explicit calls of the non-allocating deallocation functions operator delete(void*, void*)
// and operator delete[](void*, void*), <new>'s definitions, which perform no action
#include <new>
int main() { int x = 0; operator delete(&x, &x); operator delete[](&x, &x); return x; }
