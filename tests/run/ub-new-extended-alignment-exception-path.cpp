// expect: undefined: the deallocation function of the new-expression's exception path is passed the alignment argument 32 ([expr.delete]/10: the alignment of the type of the deleted object), not the alignment argument 64 passed to the allocation function that returned the storage [new.delete.single]/11, [structure.specifications]/3.4
// [expr.new]/29 (S78, MODEL.md 14's S65 [I], CWG2592): operator new(std::size_t, std::align_val_t) called through the
// new-placement std::align_val_t(64) is a non-placement allocation function, so the exception path's deallocation function is
// [expr.delete]/9's for the type, passed its alignment 32, not the alignment argument 64
#include <new>
struct alignas(32) S { int v; S() { throw 1; } };
int main() { try { new (std::align_val_t(64)) S; } catch (int) {} }
