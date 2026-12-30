// expect: exit 0
// [new.delete.array]/1, /9 (S64, S67): an explicit call of operator new[] by its operator-function-id, its storage released by
// operator delete[] (S64 to S66 a stop)
#include <new>
int main() { void* p = operator new[](8); operator delete[](p); return 0; }
