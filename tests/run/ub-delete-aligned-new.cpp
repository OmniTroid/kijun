// expect: undefined: a delete-expression whose deallocation function has no alignment parameter ([expr.delete]/9: the type has no new-extended alignment), for storage an allocation function with an alignment parameter returned [new.delete.single]/11, [structure.specifications]/3.4
// [expr.delete]/9 (S65): int has no new-extended alignment, so the delete-expression selects operator delete(void*,
// std::size_t), whose precondition is that the storage was returned by an allocation function without an alignment
// parameter ([new.delete.single]/11); operator new(std::size_t, std::align_val_t) returned it
#include <new>
int main() { int* p = new (std::align_val_t(16)) int(5); int v = *p; delete p; return v; }
