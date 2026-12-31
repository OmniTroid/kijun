// expect: undefined: the deallocation function of the delete-expression is passed the alignment argument 32 ([expr.delete]/10: the alignment of the type of the deleted object), not the alignment argument 64 passed to the allocation function that returned the storage [new.delete.single]/11, [structure.specifications]/3.4
// [expr.delete]/9, /10, [new.delete.single]/11 (S78): the delete-expression's deallocation function is passed the alignment of
// the type of the deleted object, 32, not the alignment argument 64 the allocation function that returned the storage got
#include <new>
struct alignas(32) S { int v = 3; };
int main() {
  void* v = operator new(sizeof(S), std::align_val_t(64));
  S* p = new (v) S;
  delete p;
}
