// expect: undefined: an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two) [new.delete.general]/1
// [new.delete.general]/1 (S65): 0 is no power of two ([basic.align]/4), also for the array form with std::nothrow
#include <new>
int main() { int* p = new (std::align_val_t(0), std::nothrow) int[2]; return p != nullptr; }
