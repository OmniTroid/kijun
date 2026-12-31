// expect: exit 0
// [expr.new]/20 (S78): new (std::align_val_t(64)) S for S aligned to 32: the first argument list (std::size_t,
// std::align_val_t(32), std::align_val_t(64)) matches no function, the second (the alignment argument removed) selects operator
// new(std::size_t, std::align_val_t) with 64; the storage is then deallocated by operator delete(void*, std::align_val_t)
// with that argument after an explicit destructor call ([new.delete.single]/11: the same alignment argument)
#include <new>
struct alignas(32) S { int v = 3; ~S() {} };
int main() {
  S* p = new (std::align_val_t(64)) S;
  int r = p->v;
  p->~S();
  operator delete(p, std::align_val_t(64));
  return r - 3;
}
