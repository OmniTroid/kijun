// expect: undefined
// [new.delete.single]/11 (S67): the alignment argument is not the one passed to the allocation function
#include <new>
int main() { void* p = operator new(16, std::align_val_t(32)); operator delete(p, std::align_val_t(64)); return 0; }
