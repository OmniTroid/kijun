// expect: not in the reference yet
// [new.delete.array]/1 (S64): an explicit call of operator new[] by its operator-function-id
#include <new>
int main() { void* p = operator new[](8); operator delete[](p); return 0; }
