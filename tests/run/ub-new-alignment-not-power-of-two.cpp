// expect: undefined: an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two) [new.delete.general]/1
// [new.delete.general]/1 (S65): an alignment argument that is not a valid alignment value, 3
#include <new>
int main() { int* p = new (std::align_val_t(3)) int(6); return *p; }
