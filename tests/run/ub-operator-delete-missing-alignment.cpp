// expect: undefined
// [new.delete.single]/11 (S67): operator delete(void*) for storage an allocation function with an alignment parameter returned
#include <new>
int main() { void* p = operator new(4, std::align_val_t(64)); operator delete(p); return 0; }
