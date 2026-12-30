// expect: exit 0
// [over.call.func]/3, [new.delete.single]/1, /10, /11 (S67): with <new>, calls of operator new(std::size_t), unqualified and
// after `::`, and of the deallocation functions operator delete(void*) and operator delete(void*, std::size_t), the size
// argument the allocation function's
#include <new>
int main() {
  void* p = operator new(4);
  void* q = ::operator new(8);
  ::operator delete(p);
  operator delete(q, 8);
  return p != q ? 0 : 1;
}
