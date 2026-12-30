// expect: undefined: an array delete expression whose deallocation function has no alignment parameter ([expr.delete]/9: the type has no new-extended alignment), for storage an allocation function with an alignment parameter returned [new.delete.array]/10, [structure.specifications]/3.4
// [expr.delete]/9 (S65): delete[] selects operator delete[](void*), whose precondition fails for storage operator
// new[](std::size_t, std::align_val_t) returned ([new.delete.array]/10)
#include <new>
int main() { int* p = new (std::align_val_t(16)) int[2]{1, 2}; int v = p[1]; delete[] p; return v; }
