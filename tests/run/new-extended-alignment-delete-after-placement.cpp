// expect: exit 0
// [expr.delete]/9, /10 (S78): the object a new-placement of one pointer argument created (/20's second resolution: the
// non-allocating form) in storage operator new(std::size_t, std::align_val_t) allocated with its alignment is deleted by
// operator delete(void*, std::size_t, std::align_val_t), passed the same alignment: defined ([new.delete.single]/11)
#include <new>
struct alignas(32) S { int v = 3; };
int main() {
  S* p = static_cast<S*>(operator new(sizeof(S), std::align_val_t(32)));
  new (p) S; int r = p->v; delete p;
  return r - 3;
}
