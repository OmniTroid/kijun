// expect: undefined
// [new.delete.single]/10 (S67): a pointer value that represents an address within the block, not the block's
#include <new>
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{1, 2}; operator delete(&q->b); return 0; }
