// expect: undefined
// [new.delete.general]/1, [basic.align]/4 (S67): an alignment argument that is not a valid alignment value
#include <new>
int main() { void* p = operator new(4, std::align_val_t(3)); operator delete(p, std::align_val_t(3)); return 0; }
