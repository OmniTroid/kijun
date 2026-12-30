// expect: undefined
// [new.delete.single]/11 (S67): an alignment argument where the allocation function had none
#include <new>
int main() { void* p = operator new(4); operator delete(p, std::align_val_t(16)); return 0; }
