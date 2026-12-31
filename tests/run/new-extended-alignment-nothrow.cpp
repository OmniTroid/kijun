// expect: exit 0
// [expr.new]/20 (S78): new (std::nothrow) T for a type with new-extended alignment: the first argument list (std::size_t,
// std::align_val_t, const std::nothrow_t&) selects operator new(std::size_t, std::align_val_t, const std::nothrow_t&)
// ([new.delete.single]/5), which never fails (DESIGN.md component 1); delete selects the aligned sized operator delete
#include <new>
struct alignas(32) S { int v = 3; };
int main() {
  S* p = new (std::nothrow) S;
  if (!p) return 1;
  int r = p->v; delete p;
  return r - 3;
}
