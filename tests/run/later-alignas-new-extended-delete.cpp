// expect: not in the reference yet: line 8: a delete-expression of a type with new-extended alignment, whose deallocation function has an alignment parameter ([basic.align]/3, [expr.delete]/9), is not in the reference yet
// [expr.delete]/9 (S77): for a type with new-extended alignment a deallocation function with a std::align_val_t parameter is
// preferred: not in the reference yet (the object here created by a new-placement of one pointer argument, S62's form)
#include <new>
struct alignas(32) S { int v = 3; };
int main() {
  S* p = static_cast<S*>(operator new(sizeof(S), std::align_val_t(32)));
  new (p) S; delete p;
  return 0;
}
