// expect: exit 0
// [expr.new]/20, [basic.align]/1 (S78): storage a new-expression of a type with new-extended alignment obtained from operator
// new(std::size_t, std::align_val_t) is aligned to the alignment argument (Alloc.align), so an object placed at an offset in it
// that is a multiple of its type's alignment meets it, at every address of the storage (S69's regions)
#include <new>
struct alignas(64) B { unsigned char buf[128]; };
struct alignas(32) T { int v; };
int main() {
  B* b = new B;
  T* t = new (b->buf + 32) T{6};
  int r = t->v;
  delete b;
  return r - 6;
}
