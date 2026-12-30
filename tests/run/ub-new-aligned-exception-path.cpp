// expect: undefined: the deallocation function of the new-expression's exception path, which has no alignment parameter ([expr.new]/29, [expr.delete]/9), called for storage an allocation function with an alignment parameter returned [new.delete.single]/11, [structure.specifications]/3.4
// [expr.new]/27, /29 (S65's [I], docs/UNCLEAR.md, CWG2592): operator new(std::size_t, std::align_val_t), the "corresponding
// non-placement function" of [new.delete.single]/6, gets the normal deallocation function lookup, which for S, without
// new-extended alignment, selects operator delete(void*, std::size_t) ([expr.delete]/9): when the constructor throws, that
// function is called for storage with an alignment parameter's, and its precondition fails ([new.delete.single]/11). Clang
// and GCC call operator delete(void*, std::align_val_t) instead.
#include <new>
struct S { S() { throw 1; } };
int main() { try { new (std::align_val_t(16)) S; } catch (int) { return 3; } return 0; }
