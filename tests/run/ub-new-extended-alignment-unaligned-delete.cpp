// expect: undefined: a deallocation function without an alignment parameter called for storage an allocation function with an alignment parameter returned [new.delete.single]/11, [structure.specifications]/3.4
// [new.delete.single]/11 (S78): the storage of a new-expression of a type with new-extended alignment came from operator
// new(std::size_t, std::align_val_t); operator delete(void*, std::size_t) has no alignment parameter
#include <new>
struct alignas(64) S { int x = 1; };
int main() { S* s = new S; operator delete(s, sizeof(S)); }
