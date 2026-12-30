// expect: exit 0
// [new.delete.single]/1, /11 (S67): operator new(std::size_t, std::align_val_t) and its deallocation functions with the same
// alignment argument, sized or not, and the array forms ([new.delete.array]/1, /10)
#include <new>
int main() {
  void* p = operator new(16, std::align_val_t(32));
  void* q = operator new(16, std::align_val_t(64));
  void* r = operator new[](24, std::align_val_t(32));
  void* s = operator new(8, std::align_val_t(16), std::nothrow);
  operator delete(p, std::align_val_t(32));
  operator delete(q, 16, std::align_val_t(64));
  operator delete[](r, 24, std::align_val_t(32));
  operator delete(s, std::align_val_t(16), std::nothrow);
  return 0;
}
